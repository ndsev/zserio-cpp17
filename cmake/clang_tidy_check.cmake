# Script called from clang_tidy_utils.cmake to run checks for unexpected warnings.
#
# Prerequisites:
#   CMake 3.15+
#
# Expected definitions:
#   SINGLE_LOG_FILES  List of single log files to use.
#   OUTPUT_LOG_FILE   Output file which will contain all single log files.
#   SUPPRESSIONS_FILE Suppressions file for clang-tidy warnings. If any warnings are fired but not suppressed,
#                     the clang-tidy target will fail.
#                     Syntax:
#                       rule-definition                    # suppress rule everywhere
#                       rule-definition:path-regex         # suppress rule on matching paths
#                       rule-definition:path-regex:10      # suppress rule on matching line
#                       rule-definition:path-regex:10:1    # suppress rule on matching location
#   WERROR            Ends with an error in case of any unsuppressed clang-tidy warnings.
#   WERROR_UNUSED_SUPPRESSIONS
#                     Fires an error in case of unused suppressions.
cmake_minimum_required(VERSION 3.15.0)

# placeholders (control characters) for characters which have a special meaning in CMake lists
#
# Note that an unbalanced square bracket or a trailing backslash prevents the following semicolon from being
# used as a list separator.
string(ASCII 1 OPENING_BRACKET_PLACEHOLDER)
string(ASCII 2 CLOSING_BRACKET_PLACEHOLDER)
string(ASCII 3 BACKSLASH_PLACEHOLDER)
string(ASCII 4 SEMICOLON_PLACEHOLDER)

# replaces special characters by placeholders so that the text can be safely stored in a list
function(encode_list_chars TEXT ENCODED_TEXT_VAR)
    string(REPLACE "[" "${OPENING_BRACKET_PLACEHOLDER}" TEXT "${TEXT}")
    string(REPLACE "]" "${CLOSING_BRACKET_PLACEHOLDER}" TEXT "${TEXT}")
    string(REPLACE "\\" "${BACKSLASH_PLACEHOLDER}" TEXT "${TEXT}")
    string(REPLACE ";" "${SEMICOLON_PLACEHOLDER}" TEXT "${TEXT}")
    set("${ENCODED_TEXT_VAR}" "${TEXT}" PARENT_SCOPE)
endfunction()

# restores special characters replaced by encode_list_chars
function(decode_list_chars TEXT DECODED_TEXT_VAR)
    string(REPLACE "${OPENING_BRACKET_PLACEHOLDER}" "[" TEXT "${TEXT}")
    string(REPLACE "${CLOSING_BRACKET_PLACEHOLDER}" "]" TEXT "${TEXT}")
    string(REPLACE "${BACKSLASH_PLACEHOLDER}" "\\" TEXT "${TEXT}")
    string(REPLACE "${SEMICOLON_PLACEHOLDER}" ";" TEXT "${TEXT}")
    set("${DECODED_TEXT_VAR}" "${TEXT}" PARENT_SCOPE)
endfunction()

# splits suppression to RULE and PATH_MATCHER parts
function(get_matchers SUPPRESSION RULE_VAR PATH_MATCHER_VAR)
    set(RULE)
    set(PATH_MATCHER)

    string(REPLACE ":" ";" SUPPRESSION_PARTS "${SUPPRESSION}")
    list(LENGTH SUPPRESSION_PARTS NUM_PARTS)
    list(GET SUPPRESSION_PARTS 0 RULE)
    decode_list_chars("${RULE}" RULE)
    set("${RULE_VAR}" "${RULE}" PARENT_SCOPE)

    if (${NUM_PARTS} GREATER 1)
        list(GET SUPPRESSION_PARTS 1 PATH_MATCHER)
        string(REPLACE "/" "[/\\\\]" PATH_MATCHER  "${PATH_MATCHER}")
    endif ()
    if (${NUM_PARTS} GREATER 2)
        list(GET SUPPRESSION_PARTS 2 LINE)
        set(PATH_MATCHER "${PATH_MATCHER}:${LINE}")
    endif ()
    if (${NUM_PARTS} GREATER 3)
        list(GET SUPPRESSION_PARTS 3 COLUMN)
        set(PATH_MATCHER "${PATH_MATCHER}:${COLUMN}")
    endif ()
    decode_list_chars("${PATH_MATCHER}" PATH_MATCHER)
    set("${PATH_MATCHER_VAR}" "${PATH_MATCHER}" PARENT_SCOPE)
endfunction()

# strips commensts and both leading and trailing whitespaces
function(strip_suppressions SUPPRESSIONS_LINES SUPPRESSIONS_LINES_VAR)
    foreach(SUPPRESSION ${SUPPRESSIONS_LINES})
        string(REGEX REPLACE "#.*$" "" SUPPRESSION_STRIPPED "${SUPPRESSION}")
        string(STRIP "${SUPPRESSION_STRIPPED}" SUPPRESSION_STRIPPED)
        if (NOT "${SUPPRESSION_STRIPPED}" STREQUAL "")
            list(APPEND SUPPRESSION_LINES_STRIPPED "${SUPPRESSION_STRIPPED}")
        endif ()
    endforeach()
    set("${SUPPRESSIONS_LINES_VAR}" "${SUPPRESSION_LINES_STRIPPED}" PARENT_SCOPE)
endfunction()

foreach (ARG SINGLE_LOG_FILES OUTPUT_LOG_FILE SUPPRESSIONS_FILE)
    if (NOT DEFINED ${ARG})
        message(FATAL_ERROR "Argument '${ARG}' not defined!")
    endif ()
endforeach ()

separate_arguments(SINGLE_LOG_FILES)
file(WRITE "${OUTPUT_LOG_FILE}" "")
foreach (SINGLE_LOG_FILE ${SINGLE_LOG_FILES})
    file(READ "${SINGLE_LOG_FILE}" SINGLE_LOG_FILE_CONTENT)
    file(APPEND "${OUTPUT_LOG_FILE}" "${SINGLE_LOG_FILE_CONTENT}")
    string(APPEND OUTPUT_LOG_FILE_CONTENT "${SINGLE_LOG_FILE_CONTENT}")
endforeach ()

# cannot use file(STRINGS) since the log contains characters which are special in lists
encode_list_chars("${OUTPUT_LOG_FILE_CONTENT}" OUTPUT_LOG_FILE_CONTENT)
string(REGEX REPLACE "\r?\n" ";" LOG_LINES "${OUTPUT_LOG_FILE_CONTENT}")

set(SUPPRESSIONS_FILE_CONTENT)
if (SUPPRESSIONS_FILE)
    file(READ "${SUPPRESSIONS_FILE}" SUPPRESSIONS_FILE_CONTENT)
endif ()
encode_list_chars("${SUPPRESSIONS_FILE_CONTENT}" SUPPRESSIONS_FILE_CONTENT)
string(REGEX REPLACE "\r?\n" ";" SUPPRESSIONS_LINES "${SUPPRESSIONS_FILE_CONTENT}")
strip_suppressions("${SUPPRESSIONS_LINES}" SUPPRESSIONS_LINES)

list(LENGTH SUPPRESSIONS_LINES NUM_SUPPRESSIONS)
set(UNUSED_SUPPRESSIONS "${SUPPRESSIONS_LINES}")

# parse suppressions only once, it would be slow to do it again for each warning
set(SUPPRESSION_INDEX 0)
foreach (SUPPRESSION ${SUPPRESSIONS_LINES})
    get_matchers("${SUPPRESSION}" RULE_${SUPPRESSION_INDEX} PATH_MATCHER_${SUPPRESSION_INDEX})
    math(EXPR SUPPRESSION_INDEX "${SUPPRESSION_INDEX} + 1")
endforeach ()

set(WARNING_REGEX "warning:.*${OPENING_BRACKET_PLACEHOLDER}.*${CLOSING_BRACKET_PLACEHOLDER}\$")
set(NUM_UNSUPPRESSED_WARNINGS 0)
set(IS_AFTER_MATCH FALSE)
foreach (ENCODED_LINE ${LOG_LINES})
    if (NOT "${ENCODED_LINE}" MATCHES "${WARNING_REGEX}")
        if (NOT ${IS_AFTER_MATCH})
            list(APPEND UNSUPPRESSED_LINES "${ENCODED_LINE}")
        endif ()
    else ()
        decode_list_chars("${ENCODED_LINE}" LINE)
        set(IS_AFTER_MATCH FALSE)

        set(SUPPRESSION_INDEX 0)
        while (${SUPPRESSION_INDEX} LESS ${NUM_SUPPRESSIONS})
            set(RULE "${RULE_${SUPPRESSION_INDEX}}")
            set(PATH_MATCHER "${PATH_MATCHER_${SUPPRESSION_INDEX}}")
            if ("${LINE}" MATCHES "${PATH_MATCHER}:.*\\[${RULE}\\]")
                set(IS_AFTER_MATCH TRUE)
                list(APPEND USED_SUPPRESSIONS_INDEXES ${SUPPRESSION_INDEX})
            endif ()

            math(EXPR SUPPRESSION_INDEX "${SUPPRESSION_INDEX} + 1")
            if (${IS_AFTER_MATCH})
                break()
            endif ()
        endwhile ()

        if (NOT ${IS_AFTER_MATCH})
            list(APPEND UNSUPPRESSED_LINES "${ENCODED_LINE}")
            math(EXPR NUM_UNSUPPRESSED_WARNINGS "${NUM_UNSUPPRESSED_WARNINGS} + 1")
        endif ()
    endif ()
endforeach ()

# report unsuppressed warnings
if (UNSUPPRESSED_LINES)
    list(JOIN UNSUPPRESSED_LINES "\n" UNSUPPRESSED_LOG)
    decode_list_chars("${UNSUPPRESSED_LOG}" UNSUPPRESSED_LOG)
    message(STATUS "Clang Tidy output:\n${UNSUPPRESSED_LOG}")
    if (WERROR) # emulate WarningsAsErrors
        message(FATAL_ERROR
            "Clang Tidy produced ${NUM_UNSUPPRESSED_WARNINGS} warnings which are not suppressed!")
    endif ()
endif ()

# ensure that all suppressions are used
list(SORT USED_SUPPRESSIONS_INDEXES)
list(REMOVE_DUPLICATES USED_SUPPRESSIONS_INDEXES)
list(LENGTH USED_SUPPRESSIONS_INDEXES NUM_USED_SUPPRESSIONS)
if (NUM_USED_SUPPRESSIONS GREATER 0)
    list(REMOVE_AT SUPPRESSIONS_LINES ${USED_SUPPRESSIONS_INDEXES})
endif ()
if (SUPPRESSIONS_LINES)
    list(JOIN SUPPRESSIONS_LINES "\n" UNUSED_SUPPRESSIONS)
    decode_list_chars("${UNUSED_SUPPRESSIONS}" UNUSED_SUPPRESSIONS)
    message(STATUS "Unused suppressions:\n${UNUSED_SUPPRESSIONS}")
    if (WERROR_UNUSED_SUPPRESSIONS)
        message(FATAL_ERROR "Unused suppressions detected in ${SUPPRESSIONS_FILE}!")
    endif ()
endif ()
