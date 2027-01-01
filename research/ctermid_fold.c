/* Reproducer for N39: LLVM 20.1.8 InferFunctionAttrs marks LibFunc_ctermid's
   parameter nocapture even though POSIX ctermid(s) returns s when non-NULL,
   folding ctermid(buf) == buf to 0 at -O2. Under -fno-builtin, Clang attaches
   "no-builtins" to external declarations and avoids the fold; npkcee only
   marks defined functions, leaving the declaration exposed. */
char *ctermid(char *);

int main(void) {
    char buf[9];
    return ctermid(buf) == buf;
}
