#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "sqlite3.h"
#include <stdio.h>
#include <unistd.h>

void event(int c) { if (write(1,&(char){(char)c},1)!=1) _exit(90); }

int main(int argc,char **argv)
{
    if (argc!=3) return 1;
    for (int i=0;i<2;i++) {
        lua_State *L=luaL_newstate();
        if (!L) return 2;
        luaL_openlibs(L);
        lua_pushstring(L,argv[1]);
        lua_setglobal(L,"file");
        if (luaL_dostring(L,"local f=assert(package.loadlib(file,'luaopen_bonus')); "
                            "assert(f(39)==42 and f(39)==43)")) {
            fprintf(stderr,"%s\n",lua_tostring(L,-1));
            return 3;
        }
        lua_close(L);

        sqlite3 *db=NULL;
        if (sqlite3_open(":memory:",&db)!=SQLITE_OK) return 4;
        char *error=NULL;
        if (sqlite3_enable_load_extension(db,1)!=SQLITE_OK ||
            sqlite3_load_extension(db,argv[2],"sqlite3_bonus_init",&error)!=SQLITE_OK) {
            fprintf(stderr,"%s\n",error);
            return 5;
        }
        sqlite3_stmt *s=NULL;
        if (sqlite3_enable_load_extension(db,0)!=SQLITE_OK ||
            sqlite3_prepare_v2(db,"SELECT bonus(39), bonus(39)",-1,&s,NULL)!=SQLITE_OK ||
            sqlite3_step(s)!=SQLITE_ROW || sqlite3_column_int(s,0)!=42 || sqlite3_column_int(s,1)!=43 ||
            sqlite3_finalize(s)!=SQLITE_OK || sqlite3_close(db)!=SQLITE_OK) return 6;
    }
    return 0;
}
