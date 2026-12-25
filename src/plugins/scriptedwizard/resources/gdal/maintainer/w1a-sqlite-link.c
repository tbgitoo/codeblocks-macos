#include <stdio.h>
#include <sqlite3.h>

int main(void)
{
    sqlite3* db = NULL;

    if (sqlite3_open(":memory:", &db) != SQLITE_OK)
        return 2;

    if (sqlite3_exec(db, "CREATE TABLE x(v INT); INSERT INTO x VALUES(7);", NULL, NULL, NULL) != SQLITE_OK)
    {
        sqlite3_close(db);
        return 2;
    }

    sqlite3_stmt* st = NULL;

    if (sqlite3_prepare_v2(db, "SELECT v FROM x", -1, &st, NULL) != SQLITE_OK)
    {
        sqlite3_close(db);
        return 2;
    }

    int v = 0;

    if (sqlite3_step(st) == SQLITE_ROW)
        v = sqlite3_column_int(st, 0);

    sqlite3_finalize(st);
    sqlite3_close(db);

    printf("v=%d\n", v);
    return v == 7 ? 0 : 3;
}