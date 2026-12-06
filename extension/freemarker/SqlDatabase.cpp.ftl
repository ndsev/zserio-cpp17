<#include "FileHeader.inc.ftl">
<#include "Sql.inc.ftl">
<#include "TypeInfo.inc.ftl">
<@file_header generatorDescription/>
<#assign needsParameterProvider = sql_db_needs_parameter_provider(fieldList)/>

#include <zserio/SqliteException.h>
<#if withTypeInfoCode>
#include <zserio/TypeInfo.h>
</#if>
#include <zserio/ValidationSqliteUtil.h>

<@user_include package.path, "${name}.h"/>
<@namespace_begin package.path/>

<#assign hasWithoutRowIdTable=sql_db_has_without_rowid_table(fieldList)/>
${name}::${name}(const ${types.string.name}& dbFileName, const TRelocationMap& tableToDbFileNameRelocationMap,
        const allocator_type& allocator) :
        ::zserio::AllocatorHolder<allocator_type>(allocator),
        m_tableToAttachedDbNameRelocationMap(allocator)
{
    sqlite3 *internalConnection = nullptr;
    const int sqliteOpenMode = SQLITE_OPEN_URI | SQLITE_OPEN_CREATE | SQLITE_OPEN_READWRITE;
    const int sqliteResult = sqlite3_open_v2(dbFileName.c_str(), &internalConnection, sqliteOpenMode, nullptr);
    m_db.reset(internalConnection, ::zserio::SqliteConnection::INTERNAL_CONNECTION);
    if (sqliteResult != SQLITE_OK)
    {
        throw ::zserio::SqliteException("${name}::${name}: can't open DB ") << dbFileName.c_str() << ": " <<
                ::zserio::SqliteErrorCode(sqliteResult);
    }

    <@map_type_name types.string.name types.string.name/> dbFileNameToAttachedDbNameMap(get_allocator_ref());
    for (const auto& relocation : tableToDbFileNameRelocationMap)
    {
        const ${types.string.name}& tableName = relocation.first;
        const ${types.string.name}& fileName = relocation.second;
        auto attachedDbIt = dbFileNameToAttachedDbNameMap.find(fileName);
        if (attachedDbIt == dbFileNameToAttachedDbNameMap.end())
        {
            ${types.string.name} attachedDbName =
                    ${types.string.name}(databaseName, get_allocator_ref()) + "_" + tableName;
            attachDatabase(fileName, attachedDbName);
            attachedDbIt = dbFileNameToAttachedDbNameMap.emplace(fileName, ::std::move(attachedDbName)).first;
        }
        auto emplaceResult = m_tableToAttachedDbNameRelocationMap.emplace(
                ${types.string.name}(tableName, get_allocator_ref()),
                ${types.string.name}(attachedDbIt->second, get_allocator_ref()));
        if (!emplaceResult.second)
        {
            throw ::zserio::SqliteException("${name}::${name}: can't insert ") << tableName <<
                    " into Database Relocation Map!";
        }
    }

    initTables();
}

${name}::${name}(const ${types.string.name}& dbFileName, const allocator_type& allocator) :
        ${name}(dbFileName, TRelocationMap(allocator), allocator)
{}

${name}::${name}(sqlite3* externalConnection, const TRelocationMap& tableToAttachedDbNameRelocationMap,
        const allocator_type& allocator) :
        ::zserio::AllocatorHolder<allocator_type>(allocator),
        m_tableToAttachedDbNameRelocationMap(tableToAttachedDbNameRelocationMap, allocator)
{
    m_db.reset(externalConnection, ::zserio::SqliteConnection::EXTERNAL_CONNECTION);
    initTables();
}

${name}::${name}(sqlite3* externalConnection, const allocator_type& allocator) :
        ${name}(externalConnection, TRelocationMap(allocator), allocator)
{}

${name}::~${name}()
{
    detachDatabases();
}

::zserio::SqliteConnection& ${name}::connection() noexcept
{
    return m_db;
}
<#list fieldList as field>

${field.typeInfo.typeFullName}& ${name}::<@sql_db_table_getter_name field/>() noexcept
{
    return *<@sql_field_member_name field/>;
}
</#list>

void ${name}::createSchema()
{
    const bool wasTransactionStarted = m_db.startTransaction();

<#list fieldList as field>
    <@sql_field_member_name field/>->createTable();
</#list>

    m_db.endTransaction(wasTransactionStarted);
}

void ${name}::createSchema(const <@set_type_name types.string.name/>&<#if hasWithoutRowIdTable> withoutRowIdTableNamesBlackList</#if>)
{
<#if hasWithoutRowIdTable>
    const bool wasTransactionStarted = m_db.startTransaction();

    <#list fieldList as field>
        <#if field.isWithoutRowIdTable>
    if (withoutRowIdTableNamesBlackList.find(${types.string.name}(
            tableNames[${field?index}], get_allocator_ref())) != withoutRowIdTableNamesBlackList.end())
    {
        <@sql_field_member_name field/>->createOrdinaryRowIdTable();
    }
    else
    {
        <@sql_field_member_name field/>->createTable();
    }
        <#else>
    <@sql_field_member_name field/>->createTable();
        </#if>
    </#list>

    m_db.endTransaction(wasTransactionStarted);
<#else>
    createSchema();
</#if>
}

void ${name}::deleteSchema()
{
    const bool wasTransactionStarted = m_db.startTransaction();

<#list fieldList as field>
    <@sql_field_member_name field/>->deleteTable();
</#list>

    m_db.endTransaction(wasTransactionStarted);
}

void ${name}::validate(::zserio::IValidationObserver& validationObserver<#rt>
        <#lt><#if needsParameterProvider>, IParameterProvider& parameterProvider</#if>)
{
    validationObserver.beginDatabase(${fieldList?size});
    bool continueValidation = true;
    size_t numberOfValidatedTables = 0;

<#list fieldList as field>
    if (<#if !field?is_first>continueValidation && </#if><@sql_field_member_name field/>->validate(validationObserver<#rt>
    <#if field.hasExplicitParameters>
            <#lt>,
            parameterProvider.<@sql_db_table_parameter_provider_getter field/><#rt>
    </#if>
        <#lt>, continueValidation))
    {
        ++numberOfValidatedTables;
    }
</#list>

    validationObserver.endDatabase(numberOfValidatedTables);
}

void ${name}::initTables()
{
    static const ::std::string_view EMPTY_STR = ::std::string_view();
<#list fieldList as field>
    <#if field?is_first>
    auto relocationIt = m_tableToAttachedDbNameRelocationMap.find(
            ${types.string.name}(tableNames[${field?index}], get_allocator_ref()));
    <#else>
    relocationIt = m_tableToAttachedDbNameRelocationMap.find(
            ${types.string.name}(tableNames[${field?index}], get_allocator_ref()));
    </#if>
    <@sql_field_member_name field/> = ::std::allocate_shared<${field.typeInfo.typeFullName}>(
            get_allocator_ref(), this->m_db, tableNames[${field?index}],
            relocationIt != m_tableToAttachedDbNameRelocationMap.end() ? relocationIt->second : EMPTY_STR);
    <#if field?has_next>

    </#if>
</#list>
}

void ${name}::attachDatabase(::std::string_view fileName, const ${types.string.name}& attachedDbName)
{
    const ::std::string_view sqlQuery = "ATTACH DATABASE ? AS ?";
    ::std::unique_ptr<sqlite3_stmt, ::zserio::SqliteFinalizer> statement(m_db.prepareStatement(sqlQuery));
    sqlite3_bind_text(statement.get(), 1, fileName.data(), static_cast<int>(fileName.size()), SQLITE_TRANSIENT);
    sqlite3_bind_text(statement.get(), 2, attachedDbName.data(), static_cast<int>(attachedDbName.size()),
            SQLITE_TRANSIENT);
    const int result = sqlite3_step(statement.get());
    if (result != SQLITE_DONE)
    {
        throw ::zserio::SqliteException("${name}::attachDatabase: sqlite3_step failed: ")
                << ::zserio::SqliteErrorCode(result);
    }

    m_attachedDbList.push_back(attachedDbName);
}

void ${name}::detachDatabases()
{
    const ::std::string_view sqlQuery = "DETACH DATABASE ?";
    for (const auto& attachedDb : m_attachedDbList)
    {
        try
        {
            ::std::unique_ptr<sqlite3_stmt, ::zserio::SqliteFinalizer> statement(m_db.prepareStatement(sqlQuery));
            sqlite3_bind_text(
                    statement.get(), 1, attachedDb.data(), static_cast<int>(attachedDb.size()), SQLITE_TRANSIENT);
            // ignore the result for the same reason as the exception below
            sqlite3_step(statement.get());
        }
        catch (const ::zserio::SqliteException&)
        {
            // ignore since we have no logging sub-system and we need to prevent exception in SQLDatabase destructor
        }
    }
    m_attachedDbList.clear();
}
<@namespace_end package.path/>
<#if withTypeInfoCode>
<@namespace_begin ["zserio", "detail"]/>

const ${types.typeInfo.name}& TypeInfo<${fullName}, ${types.allocator.default}>::get()
{
    using AllocatorType = ${types.allocator.default};

    static const std::array<::zserio::BasicTableInfo<AllocatorType>, ${fieldList?size}> tables = {
    <#list fieldList as field>
        <@table_info field field?has_next/>
    </#list>
    };

    static const ::zserio::detail::SqlDatabaseTypeInfo<AllocatorType> typeInfo = {
        "${schemaTypeName}", tables
    };

    return typeInfo;
}
<@namespace_end ["zserio", "detail"]/>
</#if>
