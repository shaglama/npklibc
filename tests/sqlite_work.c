/* Each mode is a fresh process. The reader test uses one connection per thread. */
#include <sqlite3.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr,"SQLite check %d failed: %s\n",__LINE__,#c); _Exit(1); } } while (0)

static sqlite3 *connect_db(int flags)
{
    sqlite3 *db=NULL;
    CHECK(sqlite3_open_v2("ledger.db",&db,flags,NULL)==SQLITE_OK);
    CHECK(sqlite3_db_mutex(db)!=NULL);
    return db;
}

static void sql(sqlite3 *db,const char *statement)
{
    int rc=sqlite3_exec(db,statement,NULL,NULL,NULL);
    if (rc!=SQLITE_OK) {
        fprintf(stderr,"SQLite %d: %s (%s)\n",rc,sqlite3_errmsg(db),statement);
        _Exit(1);
    }
}

static sqlite3_stmt *prepare(sqlite3 *db,const char *text)
{
    sqlite3_stmt *s=NULL;
    int rc=sqlite3_prepare_v2(db,text,-1,&s,NULL);
    if (rc!=SQLITE_OK) {
        fprintf(stderr,"prepare %d: %s (%s)\n",rc,sqlite3_errmsg(db),text);
        _Exit(1);
    }
    return s;
}

static void expect(sqlite3 *db,const char *text,const char *answer)
{
    sqlite3_stmt *s=prepare(db,text);
    CHECK(sqlite3_step(s)==SQLITE_ROW);
    const unsigned char *value=sqlite3_column_text(s,0);
    CHECK(value && !strcmp((const char *)value,answer));
    CHECK(sqlite3_step(s)==SQLITE_DONE && sqlite3_finalize(s)==SQLITE_OK);
}

static void seed(sqlite3 *db)
{
    expect(db,"PRAGMA journal_mode=DELETE","delete");
    sql(db,"BEGIN IMMEDIATE;"
           "CREATE TABLE accounts(id INTEGER PRIMARY KEY,balance INTEGER CHECK(balance>=0),"
           "label TEXT UNIQUE,payload BLOB NOT NULL)");
    sqlite3_stmt *s=prepare(db,"INSERT INTO accounts VALUES(?1,1000+?1,printf('row-%03d',?1),?2)");
    const int sizes[]={0,1,2047,2048,2049,8193};
    unsigned char bytes[8193];
    for (int id=1;id<=96;id++) {
        int n=sizes[(id-1)%6];
        for (int j=0;j<n;j++) bytes[j]=(unsigned char)(id*13+j*29);
        CHECK(sqlite3_bind_int(s,1,id)==SQLITE_OK);
        CHECK(sqlite3_bind_blob(s,2,bytes,n,SQLITE_TRANSIENT)==SQLITE_OK);
        CHECK(sqlite3_step(s)==SQLITE_DONE && sqlite3_reset(s)==SQLITE_OK);
    }
    CHECK(sqlite3_finalize(s)==SQLITE_OK);
    sql(db,"UPDATE accounts SET balance=balance+7 WHERE id=1;"
           "UPDATE accounts SET balance=balance-7 WHERE id=2;"
           "SAVEPOINT trial; DELETE FROM accounts WHERE id>32;"
           "ROLLBACK TO trial; RELEASE trial");
    CHECK(sqlite3_exec(db,"UPDATE accounts SET balance=-1",NULL,NULL,NULL)==SQLITE_CONSTRAINT);
    CHECK(!sqlite3_get_autocommit(db));
    sql(db,"COMMIT; BEGIN; DELETE FROM accounts; ROLLBACK");
    expect(db,"SELECT count(*) FROM accounts","96");
    expect(db,"PRAGMA integrity_check","ok");
}

static void hold(sqlite3 *db)
{
    sql(db,"BEGIN IMMEDIATE; UPDATE accounts SET balance=8 WHERE id=1");
    CHECK(write(1,"L",1)==1);
    char ack;
    CHECK(read(0,&ack,1)==1 && ack=='R');
    sql(db,"ROLLBACK");
}

static void dirty_exit(sqlite3 *db)
{
    sql(db,"PRAGMA synchronous=FULL; PRAGMA cache_size=4; BEGIN IMMEDIATE;"
           "UPDATE accounts SET balance=0,payload=zeroblob(length(payload))");
    CHECK(sqlite3_db_cacheflush(db)==SQLITE_OK);
    CHECK(!sqlite3_get_autocommit(db));
    /* Leave the journal and flushed data pages for the next process. */
    _exit(29);
}

enum { READERS=4, ROUNDS=8 };
static pthread_barrier_t phase;
static void rendezvous(void)
{
    int rc=pthread_barrier_wait(&phase);
    CHECK(!rc || rc==PTHREAD_BARRIER_SERIAL_THREAD);
}

static void balance(sqlite3 *db,int delta)
{
    sqlite3_stmt *s=prepare(db,"SELECT balance FROM accounts WHERE id<=2 ORDER BY id");
    CHECK(sqlite3_step(s)==SQLITE_ROW && sqlite3_column_int(s,0)==1008+delta);
    CHECK(sqlite3_step(s)==SQLITE_ROW && sqlite3_column_int(s,0)==995-delta);
    CHECK(sqlite3_step(s)==SQLITE_DONE && sqlite3_finalize(s)==SQLITE_OK);
}

static void *reader(void *unused)
{
    (void)unused;
    sqlite3 *db=connect_db(SQLITE_OPEN_READONLY);
    for (int round=0;round<ROUNDS;round++) {
        sql(db,"BEGIN");
        balance(db,round);
        rendezvous();
        rendezvous();
        balance(db,round);
        sql(db,"COMMIT");
        balance(db,round+1);
        rendezvous();
    }
    CHECK(sqlite3_close(db)==SQLITE_OK);
    return NULL;
}

static void parallel(sqlite3 *db)
{
    expect(db,"PRAGMA journal_mode=WAL","wal");
    sql(db,"PRAGMA wal_autocheckpoint=0; PRAGMA synchronous=FULL");
    /* Initialize the shared WAL index before racing read-only openers. */
    balance(db,0);
    pthread_t threads[READERS];
    CHECK(!pthread_barrier_init(&phase,NULL,READERS+1));
    for (int i=0;i<READERS;i++) CHECK(!pthread_create(&threads[i],NULL,reader,NULL));
    for (int round=0;round<ROUNDS;round++) {
        rendezvous();
        sql(db,"BEGIN IMMEDIATE; UPDATE accounts SET balance=balance+1 WHERE id=1;"
               "UPDATE accounts SET balance=balance-1 WHERE id=2; COMMIT");
        balance(db,round+1);
        rendezvous();
        rendezvous();
    }
    for (int i=0;i<READERS;i++) CHECK(!pthread_join(threads[i],NULL));
    CHECK(!pthread_barrier_destroy(&phase));
    int log=-1,done=-1;
    CHECK(sqlite3_wal_checkpoint_v2(db,"main",SQLITE_CHECKPOINT_TRUNCATE,&log,&done)==SQLITE_OK);
    CHECK(log==0 && done==0);
    expect(db,"PRAGMA journal_mode=DELETE","delete");
}

int main(int argc,char **argv)
{
    CHECK(argc==2 && sqlite3_libversion_number()==3050004);
    CHECK(!strcmp(sqlite3_sourceid(),SQLITE_SOURCE_ID) && sqlite3_threadsafe()==1);
    CHECK(sqlite3_compileoption_used("OMIT_LOAD_EXTENSION")==1);
    const char *mode=argv[1];
    int flags=SQLITE_OPEN_READWRITE;
    if (!strcmp(mode,"seed")) flags|=SQLITE_OPEN_CREATE;
    sqlite3 *db=connect_db(flags);
    if (!strcmp(mode,"seed")) seed(db);
    else if (!strcmp(mode,"hold")) hold(db);
    else if (!strcmp(mode,"contend")) {
        balance(db,0);
        CHECK(sqlite3_exec(db,"BEGIN IMMEDIATE",NULL,NULL,NULL)==SQLITE_BUSY);
        CHECK(sqlite3_get_autocommit(db));
    } else if (!strcmp(mode,"dirty")) dirty_exit(db);
    else if (!strcmp(mode,"recover")) {
        balance(db,0);
        expect(db,"PRAGMA integrity_check","ok");
        sql(db,"BEGIN EXCLUSIVE; ROLLBACK");
    } else if (!strcmp(mode,"parallel")) parallel(db);
    else if (!strcmp(mode,"reopen")) {
        expect(db,"PRAGMA mmap_size=1048576","1048576");
        balance(db,ROUNDS);
        expect(db,"PRAGMA integrity_check","ok");
        expect(db,"SELECT count(*) FROM accounts","96");
    } else CHECK(0);
    CHECK(sqlite3_close(db)==SQLITE_OK);
    CHECK(sqlite3_shutdown()==SQLITE_OK && sqlite3_memory_used()==0);
    return 0;
}
