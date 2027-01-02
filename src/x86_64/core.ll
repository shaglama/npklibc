; A negative result pauses expansion for an optional foreign callback.
; Keep the Nitpick cursor live until glob_step cleans up on every exit.
define i32 @glob(ptr %pattern, i32 %flags, ptr %callback, ptr %out) "split-stack" {
entry:
  %state = alloca [16 x i64], align 8
  store [16 x i64] zeroinitializer, ptr %state, align 8
  %code = getelementptr i64, ptr %state, i64 1
  %skip = icmp eq ptr %callback, null
  br label %step
step:
  %stop = phi i32 [ 0, %entry ], [ 0, %problem ], [ %answer, %ask ]
  %rc = call i32 @__npk_glob_step(ptr %state, ptr %pattern, i32 %flags, ptr %out, i32 %stop)
  %pause = icmp slt i32 %rc, 0
  br i1 %pause, label %problem, label %done
problem:
  br i1 %skip, label %step, label %ask
ask:
  %path = load ptr, ptr %state
  %err = load i32, ptr %code
  %answer = call i32 %callback(ptr %path, i32 %err)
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
