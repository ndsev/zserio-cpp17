#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "gtest/gtest.h"
#include "sql_tables/TestDb.h"
#include "test_utils/SqlUtility.h"
#include "zserio/RebindAlloc.h"

namespace sql_tables
{
namespace bad_name_table
{

using AllocatorType = TestDb::allocator_type;
using StringType = zserio::BasicString<zserio::RebindAlloc<AllocatorType, char>>;
template <typename T>
using VectorType = zserio::Vector<T, zserio::RebindAlloc<AllocatorType, T>>;

class BadNameTableTest : public ::testing::Test
{
public:
    BadNameTableTest()
    {
        const StringType dbFileName("language/sql_tables/bad_name_table_test.sqlite");
        std::remove(dbFileName.c_str());

        m_database = std::make_unique<sql_tables::TestDb>(dbFileName);
        m_database->createSchema();
    }

protected:
    std::unique_ptr<sql_tables::TestDb> m_database;
};

TEST_F(BadNameTableTest, tableCreated)
{
    ASSERT_TRUE(test_utils::isTableInDb(*m_database, "select"));
}

TEST_F(BadNameTableTest, tableOperations)
{
    BadNameTable& testTable = m_database->getSelect();
    VectorType<BadNameTable::Row> rows(1);
    BadNameTable::Row& row = rows.back();
    row.id = 1;
    row.select = 35;
    row.where = 11;
    row.order = 5;
    testTable.write(rows);

    row.order = 99;
    testTable.update(row, "TRUE");

    BadNameTable::Reader reader = testTable.createReader();
    ASSERT_TRUE(reader.hasNext());
    BadNameTable::Row readRow;
    reader.next(readRow);
    ASSERT_EQ(35, readRow.select);
    ASSERT_EQ(11, readRow.where);
    ASSERT_EQ(99, readRow.order);
    ASSERT_FALSE(reader.hasNext());
}

} // namespace bad_name_table
} // namespace sql_tables
