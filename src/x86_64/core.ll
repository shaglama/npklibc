; A negative result pauses expansion for an optional error callback (-1) or
; GLOB_ALTDIRFUNC callbacks: -2 opendir, -3 readdir, -4 closedir, -5 lstat, -6 stat.
; Keep the Nitpick cursor live until glob_step cleans up on every exit.
define i32 @glob(ptr %pattern, i32 %flags, ptr %callback, ptr %out) "split-stack" {
entry:
  %state = alloca [52 x i64], align 8
  store [52 x i64] zeroinitializer, ptr %state, align 8
  %code = getelementptr i64, ptr %state, i64 1
  %stbuf = getelementptr i64, ptr %state, i64 34
  %skip = icmp eq ptr %callback, null
  br label %step
step:
  %reply = phi i64 [ 0, %entry ], [ 0, %problem ], [ %ask_ext, %ask ],
                   [ %od_int, %do_opendir ], [ %rd_int, %do_readdir ],
                   [ 0, %do_closedir ], [ %ls_ext, %do_lstat ], [ %st_ext, %do_stat ]
  %rc = call i32 @__npk_glob_step(ptr %state, ptr %pattern, i32 %flags, ptr %out, i64 %reply)
  switch i32 %rc, label %done [
    i32 -1, label %problem
    i32 -2, label %do_opendir
    i32 -3, label %do_readdir
    i32 -4, label %do_closedir
    i32 -5, label %do_lstat
    i32 -6, label %do_stat
  ]
problem:
  br i1 %skip, label %step, label %ask
ask:
  %path = load ptr, ptr %state
  %err = load i32, ptr %code
  %answer = call i32 %callback(ptr %path, i32 %err)
  %ask_ext = sext i32 %answer to i64
  br label %step
do_opendir:
  %od_path = load ptr, ptr %state
  %od_slot = getelementptr i64, ptr %out, i64 6
  %od_fn = load ptr, ptr %od_slot
  %od_res = call ptr %od_fn(ptr %od_path)
  %od_int = ptrtoint ptr %od_res to i64
  br label %step
do_readdir:
  %rd_dir = load ptr, ptr %state
  %rd_slot = getelementptr i64, ptr %out, i64 5
  %rd_fn = load ptr, ptr %rd_slot
  %rd_res = call ptr %rd_fn(ptr %rd_dir)
  %rd_int = ptrtoint ptr %rd_res to i64
  br label %step
do_closedir:
  %cd_dir = load ptr, ptr %state
  %cd_slot = getelementptr i64, ptr %out, i64 4
  %cd_fn = load ptr, ptr %cd_slot
  call void %cd_fn(ptr %cd_dir)
  br label %step
do_lstat:
  %ls_path = load ptr, ptr %state
  %ls_slot = getelementptr i64, ptr %out, i64 7
  %ls_fn = load ptr, ptr %ls_slot
  %ls_res = call i32 %ls_fn(ptr %ls_path, ptr %stbuf)
  %ls_ext = sext i32 %ls_res to i64
  br label %step
do_stat:
  %st_path = load ptr, ptr %state
  %st_slot = getelementptr i64, ptr %out, i64 8
  %st_fn = load ptr, ptr %st_slot
  %st_res = call i32 %st_fn(ptr %st_path, ptr %stbuf)
  %st_ext = sext i32 %st_res to i64
  br label %step
done:
  ret i32 %rc
}

; Pause for filter (-2) and sort comparator (-3) callbacks while keeping
; the Nitpick state frame live on the stack.
define i32 @scandir(ptr %path, ptr %namelist, ptr %filter, ptr %compar) "split-stack" {
entry:
  %state = alloca [12 x i64], align 8
  store [12 x i64] zeroinitializer, ptr %state, align 8
  %slot_a = getelementptr i64, ptr %state, i64 5
  %slot_b = getelementptr i64, ptr %state, i64 6
  %hf_b = icmp ne ptr %filter, null
  %hf = zext i1 %hf_b to i32
  %hc_b = icmp ne ptr %compar, null
  %hc = zext i1 %hc_b to i32
  br label %step
step:
  %ans = phi i32 [ 0, %entry ], [ %f_rc, %do_filter ], [ %c_rc, %do_compar ]
  %rc = call i32 @__npk_scandir_step(ptr %state, ptr %path, i32 %hf, i32 %hc, i32 %ans, ptr %namelist)
  %is_filter = icmp eq i32 %rc, -2
  br i1 %is_filter, label %do_filter, label %check_compar
check_compar:
  %is_compar = icmp eq i32 %rc, -3
  br i1 %is_compar, label %do_compar, label %done
do_filter:
  %entry_ptr = load ptr, ptr %slot_a
  %f_rc = call i32 %filter(ptr %entry_ptr)
  br label %step
do_compar:
  %a_ptr = load ptr, ptr %slot_a
  %b_ptr = load ptr, ptr %slot_b
  %c_rc = call i32 %compar(ptr %a_ptr, ptr %b_ptr)
  br label %step
done:
  ret i32 %rc
}

define internal i32 @run_walk(ptr %path, ptr %fn, i32 %nopenfd, i32 %flags, i32 %is_nftw) "split-stack" {
entry:
  %state = alloca [16 x i64], align 8
  store [16 x i64] zeroinitializer, ptr %state, align 8
  %st = alloca [18 x i64], align 8
  %ftwbuf = alloca [2 x i32], align 4
  %path_slot = getelementptr i64, ptr %state, i64 4
  %type_slot = getelementptr i64, ptr %state, i64 11
  %nftw_flag = icmp ne i32 %is_nftw, 0
  br label %step
step:
  %ans = phi i32 [ 0, %entry ], [ %cb_n, %call_nftw ], [ %cb_f, %call_ftw ]
  %rc = call i32 @__npk_nftw_step(ptr %state, ptr %path, i32 %nopenfd, i32 %flags, i32 %is_nftw, ptr %st, ptr %ftwbuf, i32 %ans)
  %pause = icmp eq i32 %rc, -2
  br i1 %pause, label %dispatch, label %done
dispatch:
  %cur_path = load ptr, ptr %path_slot
  %cur_type64 = load i64, ptr %type_slot
  %cur_type = trunc i64 %cur_type64 to i32
  br i1 %nftw_flag, label %call_nftw, label %call_ftw
call_nftw:
  %cb_n = call i32 %fn(ptr %cur_path, ptr %st, i32 %cur_type, ptr %ftwbuf)
  br label %step
call_ftw:
  %cb_f = call i32 %fn(ptr %cur_path, ptr %st, i32 %cur_type)
  br label %step
done:
  ret i32 %rc
}

define i32 @ftw(ptr %path, ptr %fn, i32 %nopenfd) "split-stack" {
  %rc = tail call i32 @run_walk(ptr %path, ptr %fn, i32 %nopenfd, i32 0, i32 0)
  ret i32 %rc
}

define i32 @nftw(ptr %path, ptr %fn, i32 %nopenfd, i32 %flags) "split-stack" {
  %rc = tail call i32 @run_walk(ptr %path, ptr %fn, i32 %nopenfd, i32 %flags, i32 1)
  ret i32 %rc
}

define i32 @getopt_long(i32 %argc, ptr %argv, ptr %spec, ptr %longopts, ptr %longindex) "split-stack" {
  %rc = tail call i32 @__npk_getopt_long(i32 %argc, ptr %argv, ptr %spec, ptr %longopts, ptr %longindex, i32 0)
  ret i32 %rc
}

define i32 @getopt_long_only(i32 %argc, ptr %argv, ptr %spec, ptr %longopts, ptr %longindex) "split-stack" {
  %rc = tail call i32 @__npk_getopt_long(i32 %argc, ptr %argv, ptr %spec, ptr %longopts, ptr %longindex, i32 1)
  ret i32 %rc
}

; Each launch is prepared and finished in Nitpick. __npk_vfork runs the child
; in between and returns once it has left the shared memory.
declare i64 @__npk_vfork(ptr)

define internal i32 @run_spawn(ptr %pid, ptr %path, ptr %actions, ptr %attr, ptr %argv, ptr %env, i32 %find) "split-stack" {
entry:
  %code = alloca i32, align 4
  store i32 0, ptr %code
  %request = call ptr @__npk_spawn_begin(ptr %path, ptr %actions, ptr %attr, ptr %argv, ptr %env, i32 %find, ptr %code)
  %failed = icmp eq ptr %request, null
  br i1 %failed, label %early, label %run
early:
  %why = load i32, ptr %code
  ret i32 %why
run:
  %child = call i64 @__npk_vfork(ptr %request)
  %rc = call i32 @__npk_spawn_end(ptr %request, i64 %child, ptr %pid)
  ret i32 %rc
}

define i32 @posix_spawn(ptr %pid, ptr %path, ptr %actions, ptr %attr, ptr %argv, ptr %env) "split-stack" {
  %rc = tail call i32 @run_spawn(ptr %pid, ptr %path, ptr %actions, ptr %attr, ptr %argv, ptr %env, i32 0)
  ret i32 %rc
}

define i32 @posix_spawnp(ptr %pid, ptr %file, ptr %actions, ptr %attr, ptr %argv, ptr %env) "split-stack" {
  %rc = tail call i32 @run_spawn(ptr %pid, ptr %file, ptr %actions, ptr %attr, ptr %argv, ptr %env, i32 1)
  ret i32 %rc
}

define ptr @popen(ptr %command, ptr %mode) "split-stack" {
entry:
  %request = call ptr @__npk_popen_begin(ptr %command, ptr %mode)
  %failed = icmp eq ptr %request, null
  br i1 %failed, label %early, label %run
early:
  ret ptr null
run:
  %child = call i64 @__npk_vfork(ptr %request)
  %file = call ptr @__npk_popen_end(ptr %request, i64 %child)
  ret ptr %file
}

; A cancellation point on entry and after the shell has been collected.
define i32 @system(ptr %command) "split-stack" {
entry:
  %code = alloca i32, align 4
  store i32 0, ptr %code
  call void @pthread_testcancel()
  %request = call ptr @__npk_system_begin(ptr %command, ptr %code)
  %failed = icmp eq ptr %request, null
  br i1 %failed, label %early, label %run
early:
  %probe = load i32, ptr %code
  ret i32 %probe
run:
  %child = call i64 @__npk_vfork(ptr %request)
  %rc = call i32 @__npk_system_end(ptr %request, i64 %child)
  call void @pthread_testcancel()
  ret i32 %rc
}

; C23 7.24.1.3 floating-point to string conversions reuse the checked formatter.
define i32 @strfromf(ptr %s, i64 %n, ptr %fmt, float %fp) "split-stack" {
  %slot = alloca double, align 8
  %d = fpext float %fp to double
  store double %d, ptr %slot, align 8
  %rc = call i32 @__npk_strfrom(ptr %s, i64 %n, ptr %fmt, ptr %slot, i64 8)
  ret i32 %rc
}

define i32 @strfromd(ptr %s, i64 %n, ptr %fmt, double %fp) "split-stack" {
  %slot = alloca double, align 8
  store double %fp, ptr %slot, align 8
  %rc = call i32 @__npk_strfrom(ptr %s, i64 %n, ptr %fmt, ptr %slot, i64 8)
  ret i32 %rc
}

define i32 @strfroml(ptr %s, i64 %n, ptr %fmt, x86_fp80 %fp) "split-stack" {
  %slot = alloca x86_fp80, align 16
  store x86_fp80 %fp, ptr %slot, align 16
  %rc = call i32 @__npk_strfrom(ptr %s, i64 %n, ptr %fmt, ptr %slot, i64 16)
  ret i32 %rc
}

; Package 804: LFS64 LP64 ABI aliases and GNU/POSIX spawn chdir aliases.
@glob64 = alias i32 (ptr, i32, ptr, ptr), ptr @glob
@globfree64 = alias void (ptr), ptr @globfree
@readdir64 = alias ptr (ptr), ptr @readdir
@scandir64 = alias i32 (ptr, ptr, ptr, ptr), ptr @scandir
@alphasort64 = alias i32 (ptr, ptr), ptr @alphasort
@versionsort64 = alias i32 (ptr, ptr), ptr @versionsort
@lockf64 = alias i32 (i32, i32, i64), ptr @lockf
@posix_fadvise64 = alias i32 (i32, i64, i64, i32), ptr @posix_fadvise
@posix_fallocate64 = alias i32 (i32, i64, i64), ptr @posix_fallocate
@fopen64 = alias ptr (ptr, ptr), ptr @fopen
@freopen64 = alias ptr (ptr, ptr, ptr), ptr @freopen
@tmpfile64 = alias ptr (), ptr @tmpfile
@fseeko64 = alias i32 (ptr, i64, i32), ptr @fseek
@ftello64 = alias i64 (ptr), ptr @ftell
@fgetpos64 = alias i32 (ptr, ptr), ptr @fgetpos
@fsetpos64 = alias i32 (ptr, ptr), ptr @fsetpos
@statvfs64 = alias i32 (ptr, ptr), ptr @statvfs
@fstatvfs64 = alias i32 (i32, ptr), ptr @fstatvfs
@posix_spawn_file_actions_addchdir_np = alias i32 (ptr, ptr), ptr @posix_spawn_file_actions_addchdir
@posix_spawn_file_actions_addfchdir_np = alias i32 (ptr, i32), ptr @posix_spawn_file_actions_addfchdir

; The time zone data has the same lock as the log state, so the header's
; time comes first. Waiting for the daemon comes last, without the lock.
declare hidden void @__npk_log_time(ptr)
define void @vsyslog(i32 %pri, ptr %fmt, ptr %ap) "split-stack" null_pointer_is_valid {
  %stamp = alloca [17 x i8]
  %on = call i32 @__npk_log_enabled(i32 %pri)
  %masked = icmp eq i32 %on, 0
  br i1 %masked, label %done, label %log
log:
  call void @__npk_log_time(ptr %stamp)
  %pending = call ptr @__npk_vsyslog_at(i32 %pri, ptr %fmt, ptr %ap, ptr %stamp)
  %sent = icmp eq ptr %pending, null
  br i1 %sent, label %done, label %wait
wait:
  call void @__npk_log_finish(ptr %pending)
  br label %done
done:
  ret void
}

; Variadic syslog bridge (void return).
define void @syslog(i32 %pri, ptr %fmt, ...) null_pointer_is_valid {
  %ap = alloca { i32, i32, ptr, ptr }, align 16
  call void @llvm.va_start.p0(ptr %ap)
  call void @vsyslog(i32 %pri, ptr %fmt, ptr %ap) noinline
  call void @llvm.va_end.p0(ptr %ap)
  ret void
}

; XSI <search.h> foreign callback trampolines.
define internal ptr @run_lsearch(ptr %key, ptr %base, ptr %nelp, i64 %width, ptr %compar, i32 %insert) "split-stack" {
entry:
  %st = alloca [4 x i64], align 8
  store [4 x i64] zeroinitializer, ptr %st, align 8
  %cur_slot = getelementptr i64, ptr %st, i64 1
  %res_slot = getelementptr i64, ptr %st, i64 2
  br label %step
step:
  %cmp = phi i32 [ 0, %entry ], [ %ans, %ask ]
  %more = call i32 @__npk_lsearch_step(ptr %st, ptr %key, ptr %base, ptr %nelp, i64 %width, i32 %insert, i32 %cmp)
  %done = icmp eq i32 %more, 0
  br i1 %done, label %finish, label %ask
ask:
  %elem = load ptr, ptr %cur_slot
  %ans = call i32 %compar(ptr %key, ptr %elem)
  br label %step
finish:
  %res = load ptr, ptr %res_slot
  ret ptr %res
}

define ptr @lfind(ptr %key, ptr %base, ptr %nelp, i64 %width, ptr %compar) "split-stack" {
  %r = tail call ptr @run_lsearch(ptr %key, ptr %base, ptr %nelp, i64 %width, ptr %compar, i32 0)
  ret ptr %r
}

define ptr @lsearch(ptr %key, ptr %base, ptr %nelp, i64 %width, ptr %compar) "split-stack" {
  %r = tail call ptr @run_lsearch(ptr %key, ptr %base, ptr %nelp, i64 %width, ptr %compar, i32 1)
  ret ptr %r
}

define internal ptr @run_tree(ptr %key, ptr %rootp, ptr %compar, i32 %op) "split-stack" {
entry:
  %st = alloca [136 x i64], align 8
  store [136 x i64] zeroinitializer, ptr %st, align 8
  %kslot = getelementptr i64, ptr %st, i64 1
  %rslot = getelementptr i64, ptr %st, i64 2
  br label %step
step:
  %cmp = phi i32 [ 0, %entry ], [ %ans, %ask ]
  %more = call i32 @__npk_tree_step(ptr %st, ptr %key, ptr %rootp, i32 %op, i32 %cmp)
  %done = icmp eq i32 %more, 0
  br i1 %done, label %finish, label %ask
ask:
  %node_key = load ptr, ptr %kslot
  %ans = call i32 %compar(ptr %key, ptr %node_key)
  br label %step
finish:
  %res = load ptr, ptr %rslot
  ret ptr %res
}

define ptr @tfind(ptr %key, ptr %rootp, ptr %compar) "split-stack" {
  %r = tail call ptr @run_tree(ptr %key, ptr %rootp, ptr %compar, i32 0)
  ret ptr %r
}

define ptr @tsearch(ptr %key, ptr %rootp, ptr %compar) "split-stack" {
  %r = tail call ptr @run_tree(ptr %key, ptr %rootp, ptr %compar, i32 1)
  ret ptr %r
}

define ptr @tdelete(ptr %key, ptr %rootp, ptr %compar) "split-stack" {
  %r = tail call ptr @run_tree(ptr %key, ptr %rootp, ptr %compar, i32 2)
  ret ptr %r
}

define void @twalk(ptr %root, ptr %action) "split-stack" {
entry:
  %st = alloca [132 x i64], align 8
  %skip = icmp eq ptr %action, null
  br i1 %skip, label %done, label %init
init:
  store [132 x i64] zeroinitializer, ptr %st, align 8
  %nslot = getelementptr i64, ptr %st, i64 1
  %vslot = getelementptr i64, ptr %st, i64 2
  %lslot = getelementptr i64, ptr %st, i64 3
  br label %step
step:
  %more = call i32 @__npk_twalk_step(ptr %st, ptr %root)
  %fin = icmp eq i32 %more, 0
  br i1 %fin, label %done, label %visit
visit:
  %node = load ptr, ptr %nslot
  %v64 = load i64, ptr %vslot
  %l64 = load i64, ptr %lslot
  %v32 = trunc i64 %v64 to i32
  %l32 = trunc i64 %l64 to i32
  call void %action(ptr %node, i32 %v32, i32 %l32)
  br label %step
done:
  ret void
}

define void @tdestroy(ptr %root, ptr %free_node) "split-stack" {
entry:
  %st = alloca [132 x i64], align 8
  store [132 x i64] zeroinitializer, ptr %st, align 8
  %kslot = getelementptr i64, ptr %st, i64 1
  %hf_b = icmp ne ptr %free_node, null
  %hf = zext i1 %hf_b to i32
  br label %step
step:
  %more = call i32 @__npk_tdestroy_step(ptr %st, ptr %root, i32 %hf)
  %fin = icmp eq i32 %more, 0
  br i1 %fin, label %done, label %release
release:
  %k = load ptr, ptr %kslot
  call void %free_node(ptr %k)
  br label %step
done:
  ret void
}

declare i32 @setgroups(i64, ptr)
define i32 @initgroups(ptr %user, i32 %group) "split-stack" {
  %count = alloca i64
  %list = call ptr @__npk_initial_groups(ptr %user, i32 %group, ptr %count)
  %failed = icmp eq ptr %list, null
  br i1 %failed, label %error, label %apply
error:
  ret i32 -1
apply:
  %n = load i64, ptr %count
  %rc = call i32 @setgroups(i64 %n, ptr %list)
  call void @free(ptr %list)
  ret i32 %rc
}

define void @psiginfo(ptr %info, ptr %message) "split-stack" {
  %signal = load i32, ptr %info
  call void @psignal(i32 %signal, ptr %message)
  ret void
}
; Message lookups. The language unit names the catalog locale of the
; category and the codeset before the process-data lock is taken.
declare hidden ptr @__npk_locale_name(i32, ptr, ptr)
define internal ptr @message(ptr %domain, ptr %m1, ptr %m2, i64 %n, i32 %category, ptr %locale) "split-stack" {
  %utf8 = alloca i64
  store i64 0, ptr %utf8
  %name = call ptr @__npk_locale_name(i32 %category, ptr %locale, ptr %utf8)
  %wide = load i64, ptr %utf8
  %text = call ptr @__npk_message(ptr %domain, ptr %m1, ptr %m2, i64 %n, i32 %category, ptr %name, i64 %wide)
  ret ptr %text
}
define ptr @gettext(ptr %a) "split-stack" {
  %text = call ptr @message(ptr null, ptr %a, ptr null, i64 1, i32 5, ptr null)
  ret ptr %text
}
define ptr @gettext_l(ptr %a, ptr %l) "split-stack" {
  %text = call ptr @message(ptr null, ptr %a, ptr null, i64 1, i32 5, ptr %l)
  ret ptr %text
}
define ptr @dgettext(ptr %d, ptr %a) "split-stack" {
  %text = call ptr @message(ptr %d, ptr %a, ptr null, i64 1, i32 5, ptr null)
  ret ptr %text
}
define ptr @dgettext_l(ptr %d, ptr %a, ptr %l) "split-stack" {
  %text = call ptr @message(ptr %d, ptr %a, ptr null, i64 1, i32 5, ptr %l)
  ret ptr %text
}
define ptr @dcgettext(ptr %d, ptr %a, i32 %c) "split-stack" {
  %text = call ptr @message(ptr %d, ptr %a, ptr null, i64 1, i32 %c, ptr null)
  ret ptr %text
}
define ptr @dcgettext_l(ptr %d, ptr %a, i32 %c, ptr %l) "split-stack" {
  %text = call ptr @message(ptr %d, ptr %a, ptr null, i64 1, i32 %c, ptr %l)
  ret ptr %text
}
define ptr @ngettext(ptr %a, ptr %b, i64 %n) "split-stack" {
  %text = call ptr @message(ptr null, ptr %a, ptr %b, i64 %n, i32 5, ptr null)
  ret ptr %text
}
define ptr @ngettext_l(ptr %a, ptr %b, i64 %n, ptr %l) "split-stack" {
  %text = call ptr @message(ptr null, ptr %a, ptr %b, i64 %n, i32 5, ptr %l)
  ret ptr %text
}
define ptr @dngettext(ptr %d, ptr %a, ptr %b, i64 %n) "split-stack" {
  %text = call ptr @message(ptr %d, ptr %a, ptr %b, i64 %n, i32 5, ptr null)
  ret ptr %text
}
define ptr @dngettext_l(ptr %d, ptr %a, ptr %b, i64 %n, ptr %l) "split-stack" {
  %text = call ptr @message(ptr %d, ptr %a, ptr %b, i64 %n, i32 5, ptr %l)
  ret ptr %text
}
define ptr @dcngettext(ptr %d, ptr %a, ptr %b, i64 %n, i32 %c) "split-stack" {
  %text = call ptr @message(ptr %d, ptr %a, ptr %b, i64 %n, i32 %c, ptr null)
  ret ptr %text
}
define ptr @dcngettext_l(ptr %d, ptr %a, ptr %b, i64 %n, i32 %c, ptr %l) "split-stack" {
  %text = call ptr @message(ptr %d, ptr %a, ptr %b, i64 %n, i32 %c, ptr %l)
  ret ptr %text
}
define ptr @catopen(ptr %name, i32 %flag) "split-stack" {
  %utf8 = alloca i64
  %locale = call ptr @__npk_locale_name(i32 5, ptr null, ptr %utf8)
  %catalog = call ptr @__npk_catopen_at(ptr %name, i32 %flag, ptr %locale)
  ret ptr %catalog
}
