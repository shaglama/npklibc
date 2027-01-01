/* Print matching lines from a quoted list of file patterns. */
#define _POSIX_C_SOURCE 200809L
#include <locale.h>
#include <regex.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <wordexp.h>

static int scan(const regex_t *pattern, const char *name)
{
    FILE *file=fopen(name,"r");
    if (!file) { perror(name); return 2; }
    char *line=NULL;
    size_t cap=0, number=0;
    int status=1;
    for (;;) {
        ssize_t n=getline(&line,&cap,file);
        if (n<0) {
            if (!feof(file) || ferror(file)) status=2;
            break;
        }
        number++;
        if (n && line[n-1]=='\n') line[n-1]=0;
        int rc=regexec(pattern,line,0,NULL,0);
        if (rc==REG_NOMATCH) continue;
        if (rc || printf("%s:%zu:%s\n",name,number,line)<0) { status=2; break; }
        status=0;
    }
    free(line);
    if (fclose(file)) status=2;
    return status;
}

int main(int argc,char **argv)
{
    if (argc!=3) {
        fprintf(stderr,"usage: findtext expression 'file patterns'\n");
        return 2;
    }
    setlocale(LC_CTYPE,"");
    regex_t pattern;
    int rc=regcomp(&pattern,argv[1],REG_EXTENDED|REG_NOSUB);
    if (rc) {
        char msg[128];
        regerror(rc,&pattern,msg,sizeof msg);
        fprintf(stderr,"%s\n",msg);
        return 2;
    }
    wordexp_t files={0};
    rc=wordexp(argv[2],&files,WRDE_NOCMD|WRDE_UNDEF);
    if (rc) {
        if (rc==WRDE_NOSPACE) wordfree(&files);
        fprintf(stderr,"cannot expand file list\n");
        regfree(&pattern);
        return 2;
    }
    int status=1;
    for (size_t i=0;i<files.we_wordc;i++) {
        int result=scan(&pattern,files.we_wordv[i]);
        if (status!=2 && result!=1) status=result;
    }
    wordfree(&files);
    regfree(&pattern);
    return fflush(stdout)?2:status;
}
