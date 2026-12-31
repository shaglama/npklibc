/* Use the same engine options and prepared statements for each static libc. */
#include <sqlite3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define NPK_BENCH_CLOCK_ID 3L
#include "timer.h"

#define CHECK(c) do { if (!(c)) { fprintf(stderr,"SQLite benchmark failed at %d\n",__LINE__); exit(1); } } while (0)

enum { ROWS=4096, LOOKUPS=4*ROWS, SCANS=8 };
static void sql(sqlite3 *db,const char *statement)
{
    CHECK(sqlite3_exec(db,statement,NULL,NULL,NULL)==SQLITE_OK);
}

static sqlite3_stmt *prepare(sqlite3 *db,const char *statement)
{
    sqlite3_stmt *s=NULL;
    CHECK(sqlite3_prepare_v2(db,statement,-1,&s,NULL)==SQLITE_OK);
    return s;
}

static void sample(const char *op,int bytes,int count,unsigned long start)
{
    unsigned long elapsed=now()-start;
    printf("%s %d %d %lu\n",op,bytes,count,elapsed);
}

static void workload(int n)
{
    sqlite3 *db=NULL;
    CHECK(sqlite3_open(":memory:",&db)==SQLITE_OK);
    sql(db,"PRAGMA page_size=4096; PRAGMA temp_store=MEMORY;"
           "CREATE TABLE t(id INTEGER PRIMARY KEY,k INTEGER UNIQUE,amount INTEGER,b BLOB)");
    unsigned char bytes[8193];
    for (int j=0;j<n;j++) bytes[j]=(unsigned char)(j*31);
    sqlite3_stmt *insert=prepare(db,"INSERT INTO t VALUES(?1,?2,?1,?3)");
    unsigned long start=now();
    sql(db,"BEGIN");
    for (int i=0;i<ROWS;i++) {
        bytes[0]=(unsigned char)i;
        bytes[n-1]=(unsigned char)(i>>8);
        CHECK(sqlite3_bind_int(insert,1,i)==SQLITE_OK);
        CHECK(sqlite3_bind_int(insert,2,(i*293)%ROWS)==SQLITE_OK);
        CHECK(sqlite3_bind_blob(insert,3,bytes,n,SQLITE_TRANSIENT)==SQLITE_OK);
        CHECK(sqlite3_step(insert)==SQLITE_DONE && sqlite3_reset(insert)==SQLITE_OK);
    }
    sql(db,"COMMIT");
    sample("insert",n,ROWS,start);
    CHECK(sqlite3_finalize(insert)==SQLITE_OK);

    sqlite3_stmt *get=prepare(db,"SELECT b FROM t WHERE k=?1");
    start=now();
    for (int j=0;j<LOOKUPS;j++) {
        int i=(j*109)%ROWS;
        CHECK(sqlite3_bind_int(get,1,(i*293)%ROWS)==SQLITE_OK && sqlite3_step(get)==SQLITE_ROW);
        const unsigned char *p=sqlite3_column_blob(get,0);
        CHECK(p && sqlite3_column_bytes(get,0)==n && p[0]==(i&255) && p[n-1]==(i>>8));
        CHECK(sqlite3_reset(get)==SQLITE_OK);
    }
    sample("lookup",n,LOOKUPS,start);
    CHECK(sqlite3_finalize(get)==SQLITE_OK);

    sqlite3_stmt *sort=prepare(db,"SELECT id FROM t ORDER BY k+0 DESC");
    start=now();
    for (int j=0;j<SCANS;j++) {
        for (int k=ROWS-1;k>=0;k--) {
            CHECK(sqlite3_step(sort)==SQLITE_ROW && (sqlite3_column_int(sort,0)*293)%ROWS==k);
        }
        CHECK(sqlite3_step(sort)==SQLITE_DONE && sqlite3_reset(sort)==SQLITE_OK);
    }
    sample("sort",n,SCANS*ROWS,start);
    CHECK(sqlite3_stmt_status(sort,SQLITE_STMTSTATUS_SORT,0)==SCANS);
    CHECK(sqlite3_finalize(sort)==SQLITE_OK);

    start=now();
    sql(db,"BEGIN; UPDATE t SET amount=amount+1; ROLLBACK");
    sample("rollback",n,ROWS,start);
    CHECK(sqlite3_changes(db)==ROWS);
    sqlite3_stmt *check=prepare(db,"SELECT count(*),sum(amount=id) FROM t");
    CHECK(sqlite3_step(check)==SQLITE_ROW && sqlite3_column_int(check,0)==ROWS &&
          sqlite3_column_int(check,1)==ROWS && sqlite3_step(check)==SQLITE_DONE);
    CHECK(sqlite3_finalize(check)==SQLITE_OK && sqlite3_close(db)==SQLITE_OK);
}

int main(int argc,char **argv)
{
    if (argc==2) {
        CHECK(!strcmp(argv[1],"--single-thread"));
        CHECK(sqlite3_config(SQLITE_CONFIG_SINGLETHREAD)==SQLITE_OK);
    } else CHECK(argc==1);
    const int sizes[]={64,2047,2048,2049,8193};
    for (unsigned i=0;i<sizeof sizes/sizeof *sizes;i++) workload(sizes[i]);
    CHECK(sqlite3_shutdown()==SQLITE_OK && sqlite3_memory_used()==0);
    return 0;
}
