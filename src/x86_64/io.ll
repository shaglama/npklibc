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

; Both read the clock that clock_gettime reads, so neither can lag behind
; it. The kernel's own time call only advances once a tick.
define i64 @time(ptr %out) "split-stack" {
entry:
  %now = alloca { i64, i64 }, align 8
  %rc = call i32 @clock_gettime(i32 0, ptr %now)
  %ok = icmp eq i32 %rc, 0
  br i1 %ok, label %read, label %error
read:
  %sec = load i64, ptr %now
  %none = icmp eq ptr %out, null
  br i1 %none, label %done, label %store
store:
  store i64 %sec, ptr %out
  br label %done
done:
  ret i64 %sec
error:
  ret i64 -1
}

; Only the obsolete time zone argument needs the system call.
define i32 @gettimeofday(ptr %out, ptr %zone) "split-stack" {
entry:
  %now = alloca { i64, i64 }, align 8
  %plain = icmp eq ptr %zone, null
  br i1 %plain, label %check, label %kernel
kernel:
  %result = tail call i32 @__npk_gettimeofday(ptr %out, ptr %zone)
  ret i32 %result
check:
  %none = icmp eq ptr %out, null
  br i1 %none, label %done, label %read
read:
  %rc = call i32 @clock_gettime(i32 0, ptr %now)
  %ok = icmp eq i32 %rc, 0
  br i1 %ok, label %store, label %error
store:
  %sec = load i64, ptr %now
  %nano_slot = getelementptr i64, ptr %now, i64 1
  %nano = load i64, ptr %nano_slot
  %micro = udiv i64 %nano, 1000
  store i64 %sec, ptr %out
  %micro_slot = getelementptr i64, ptr %out, i64 1
  store i64 %micro, ptr %micro_slot
  br label %done
done:
  ret i32 0
error:
  ret i32 -1
}
