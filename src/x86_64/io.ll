; Resolve the kernel clock on first use. Only the indirect call and
; conversion of a Linux negative result to C errno need an ABI bridge.
@__npk_vdso = external global ptr
@clock_name = private constant [21 x i8] c"__vdso_clock_gettime\00"
@kernel_clock = internal global ptr null, align 8

define i32 @clock_gettime(i32 %id, ptr %time) "split-stack" {
entry:
  %cached = load atomic ptr, ptr @kernel_clock monotonic, align 8
  %empty = icmp eq ptr %cached, null
  br i1 %empty, label %lookup, label %call
lookup:
  %image = load ptr, ptr @__npk_vdso
  %resolved = call ptr @__npk_resolve_clock(ptr %image, ptr @clock_name)
  %missing = icmp eq ptr %resolved, null
  br i1 %missing, label %fallback, label %publish
publish:
  store atomic ptr %resolved, ptr @kernel_clock monotonic, align 8
  br label %call
call:
  %func = phi ptr [ %cached, %entry ], [ %resolved, %publish ]
  %rc = call i32 %func(i32 %id, ptr %time)
  %ok = icmp eq i32 %rc, 0
  br i1 %ok, label %done, label %error
done:
  ret i32 0
error:
  %number = sub i32 0, %rc
  %slot = call ptr @__errno_location()
  store i32 %number, ptr %slot
  ret i32 -1
fallback:
  %result = tail call i32 @__npk_clock_syscall(i32 %id, ptr %time)
  ret i32 %result
}
