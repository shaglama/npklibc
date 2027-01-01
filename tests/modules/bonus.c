extern void event(int);
static int calls;
#ifdef LUA_PLUGIN
#include "lua.h"
#include "lauxlib.h"
#define PAIR "Ll"
int luaopen_bonus(lua_State *L)
{
    lua_pushinteger(L,luaL_checkinteger(L,1)+3+calls++);
    return 1;
}
#else
#include "sqlite3ext.h"
SQLITE_EXTENSION_INIT1
#define PAIR "Ss"
static void bonus(sqlite3_context *c,int argc,sqlite3_value **v)
{
    (void)argc;
    sqlite3_result_int(c,sqlite3_value_int(v[0])+3+calls++);
}
int sqlite3_bonus_init(sqlite3 *db,char **message,const sqlite3_api_routines *api)
{
    SQLITE_EXTENSION_INIT2(api)
    (void)message;
    return sqlite3_create_function(db,"bonus",1,SQLITE_UTF8,0,bonus,0,0);
}
#endif
__attribute__((constructor)) static void start(void) { event(PAIR[0]); }
__attribute__((destructor)) static void stop(void) { event(PAIR[1]); }
