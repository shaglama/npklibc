"""Thread-owned storage and synchronization at C entry points."""

# Word indices within tls.Thread.local, beyond the fixed FS slots.
LOCAL = {"lc_state": 0, "tm": 15, "datebuf": 22, "scratch": 26, "token": 30, "tcache": 32}
UNLOCKED = {"fgetc": "getc_unlocked", "fputc": "putc_unlocked",
            "getchar": "getchar_unlocked", "putchar": "putchar_unlocked"}

# Byte offset of stream.Stream.owner. abi.py checks the layout.
OWNER = 208

# Call arguments that name a live FILE. Lifecycle and flush-all need
# their own locking inside Nitpick because they can change the list.
STREAMS = {
    "fgetpwent": 0, "fgetpwent_r": 0, "fgetgrent": 0, "fgetgrent_r": 0,
    "putpwent": 1, "putgrent": 1,
    **{name: 0 for name in ("fileno", "setvbuf", "setbuf", "fgetc", "feof", "ferror", "clearerr",
                            "ftell", "fseek", "fgetpos", "fsetpos", "rewind", "fwide", "fgetwc",
                            "vfprintf", "vfwprintf", "vfscanf", "vfwscanf",
                            "__npk_c23_vfscanf", "__npk_c23_vfwscanf")},
    **{name: 1 for name in ("ungetc", "fputc", "fputs", "ungetwc", "fputwc", "fputws")},
    **{name: 2 for name in ("fgets", "fgetws", "getline")},
    **{name: 3 for name in ("fread", "fwrite", "getdelim")},
}


def declarations(unit, multibyte):
    if unit == "language":
        states = ["mb_" + k for k, v in multibyte.items() if ":mb_" in v]
        if len(states) > 13:
            raise ValueError("implicit conversion states exceed tls.Thread.local")
        LOCAL.update({key: 2 + i for i, key in enumerate(states)})
    if unit in ("core", "language", "finish"):
        print("declare ptr @llvm.thread.pointer()")
        print("@__npk_shared = external global [4 x i32]")
        print("declare void @__npk_library_lock(ptr)")
        print("declare void @__npk_library_unlock(ptr)")
    if unit == "pthreads":
        print("@__npk_shared = hidden global [4 x i32] zeroinitializer")


def slot(arg):
    print(f"  %{arg}_tp = call ptr @llvm.thread.pointer()")
    print(f"  %{arg} = getelementptr i8, ptr %{arg}_tp, i64 {176 + 8 * LOCAL[arg]}")
    if arg == "lc_state":
        print("  %global_locale = load atomic i64, ptr @process_locale acquire, align 8")
        print("  store i64 %global_locale, ptr %lc_state")


# A launch takes the process gate itself, across the clone, and strftime
# and strptime only for %s. exec must work in a signal handler that
# interrupted the gate's owner, so it takes none.
UNGATED = {"strftime", "wcsftime", "strptime",
           "__npk_spawn_begin", "__npk_popen_begin", "__npk_system_begin",
           "execv", "execvp", "execvpe", "vexecl", "vexeclp", "vexecle"}


def uses_process_gate(name, context):
    # Enumeration cursors and shared process tables use the process-data lock.
    return (("environ" in context and name not in UNGATED) or name == "getlocalename_l" or
            any(k in context for k in ("pwdb", "grdb", "hostdb", "servdb", "protodb", "netdb_cur", "htab", "log_state", "intl_state")))


def enter(name, context):
    if uses_process_gate(name, context):
        print("  %gate = getelementptr i32, ptr @__npk_shared, i64 1")
        print("  call void @__npk_library_lock(ptr %gate)")
    if name in ("atexit", "at_quick_exit", "__cxa_atexit", "__npk_pop"):
        print("  %gate = getelementptr i32, ptr @__npk_shared, i64 2")
        print("  call void @__npk_library_lock(ptr %gate)")


def stream(name, context):
    if name in STREAMS:
        pointer = f"%a{STREAMS[name]}"
    else:
        standard = {"stdin", "stdout", "stderr"}.intersection(context)
        if not standard or name.endswith("_unlocked"):
            return None
        print(f"  %file = load ptr, ptr @{standard.pop()}")
        pointer = "%file"
    # Alone in the process, an unheld stream needs neither lock nor unlock.
    print(f"""  %st_mt = load atomic i32, ptr getelementptr (i32, ptr @__npk_shared, i64 3) monotonic, align 4
  %st_wide = zext i32 %st_mt to i64
  %st_at = getelementptr i8, ptr {pointer}, i64 {OWNER}
  %st_owner = load atomic i64, ptr %st_at monotonic, align 8
  %st_any = or i64 %st_wide, %st_owner
  %st_need = icmp ne i64 %st_any, 0
  br i1 %st_need, label %st_lock, label %st_held
st_lock:
  call void @__npk_stream_lock(ptr {pointer})
  br label %st_held
st_held:""")
    return pointer


def leave(name, context, pointer):
    if pointer:
        print(f"""  br i1 %st_need, label %st_unlock, label %st_free
st_unlock:
  call void @__npk_stream_unlock(ptr {pointer})
  br label %st_free
st_free:""")
    if name == "setlocale":
        print("  %new_locale = load i64, ptr %lc_state")
        print("  store atomic i64 %new_locale, ptr @process_locale release, align 8")
    if uses_process_gate(name, context) or name in ("atexit", "at_quick_exit", "__cxa_atexit", "__npk_pop"):
        print("  call void @__npk_library_unlock(ptr %gate)")
    # Stream transfers return through Nitpick first, so incomplete output,
    # temporary storage and implicit lock ownership have been handled.
    # Guard pthread_testcancel() with an inline FS+160 (requested) check.
    if (pointer and name not in ("fileno", "feof", "ferror", "clearerr", "fwide", "ftell", "fgetpos",
                                "setbuf", "setvbuf")) or name in ("fflush", "fclose", "pclose", "vdprintf"):
        print("""  %cancel_tp = call ptr @llvm.thread.pointer()
  %cancel_ptr = getelementptr i8, ptr %cancel_tp, i64 160
  %cancel_req = load atomic i32, ptr %cancel_ptr monotonic, align 4
  %cancel_hit = icmp ne i32 %cancel_req, 0
  br i1 %cancel_hit, label %do_cancel, label %no_cancel
do_cancel:
  call void @pthread_testcancel()
  br label %no_cancel
no_cancel:""")
