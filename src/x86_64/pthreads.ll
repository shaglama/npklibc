; Clone return, indirect calls and nonreturning exits use C ABI adapters.
; Ownership and state transitions live in the Nitpick modules.
declare i64 @__npk_launch(ptr, ptr, ptr, i32)
declare void @__npk_end(i32) noreturn
declare void @exit(i32) noreturn
declare void @__npk_tcache_flush()
@__npk_account_hook = external hidden global ptr

@thrd_current = alias i64 (), ptr @pthread_self
@thrd_equal = alias i32 (i64, i64), ptr @pthread_equal
@tss_get = alias ptr (i32), ptr @pthread_getspecific
@vfork = alias i32 (), ptr @fork

define i32 @pthread_create(ptr %out, ptr %attr, ptr %fn, ptr %arg) "split-stack" {
  %rc = tail call i32 @create_worker(ptr %out, ptr %attr, ptr %fn, ptr %arg, i32 0)
  ret i32 %rc
}

define i32 @thrd_create(ptr %out, ptr %fn, ptr %arg) "split-stack" {
  %rc = tail call i32 @create_worker(ptr %out, ptr null, ptr %fn, ptr %arg, i32 1)
  ret i32 %rc
}

define internal i32 @create_worker(ptr %out, ptr %attr, ptr %fn, ptr %arg, i32 %c11) "split-stack" {
entry:
  %tp = call ptr @__npk_prepare(ptr %attr)
  %failed = icmp eq ptr %tp, null
  br i1 %failed, label %again, label %launch
again:
  %error = call i32 @__npk_create_result(i32 %c11, i32 11, i64 -12)
  ret i32 %error
launch:
  %thr = getelementptr i32, ptr @__npk_shared, i64 3
  store atomic i32 1, ptr %thr seq_cst, align 4
  %tid = call i64 @__npk_launch(ptr %tp, ptr %fn, ptr %arg, i32 %c11)
  %status = call i32 @__npk_publish(ptr %tp, i64 %tid, ptr %attr, ptr %out)
  %result = call i32 @__npk_create_result(i32 %c11, i32 %status, i64 %tid)
  ret i32 %result
}

define void @__npk_start(ptr %fn, ptr %arg, i32 %c11) noreturn "split-stack" {
entry:
  %rc = call i32 @__npk_begin()
  %ok = icmp eq i32 %rc, 0
  br i1 %ok, label %run, label %cancel
cancel:
  call void @__npk_end(i32 0)
  unreachable
run:
  %integer = icmp ne i32 %c11, 0
  br i1 %integer, label %thread, label %pthread
thread:
  %result = call i32 %fn(ptr %arg)
  call void @thrd_exit(i32 %result)
  unreachable
pthread:
  %value = call ptr %fn(ptr %arg)
  call void @pthread_exit(ptr %value)
  unreachable
}

define void @thrd_exit(i32 %result) noreturn "split-stack" {
  %wide = sext i32 %result to i64
  %value = inttoptr i64 %wide to ptr
  call void @pthread_exit(ptr %value)
  unreachable
}

define void @call_once(ptr %control, ptr %fn) "split-stack" {
  %rc = call i32 @pthread_once(ptr %control, ptr %fn)
  ret void
}

; The frame links nested pending initializers until the callback returns.
define i32 @pthread_once(ptr %control, ptr %fn) "split-stack" {
entry:
  %ready = call i32 @__npk_once_done(ptr %control)
  %complete = icmp ne i32 %ready, 0
  br i1 %complete, label %done, label %claim
claim:
  %status = tail call i32 @__npk_once_slow(ptr %control, ptr %fn)
  ret i32 %status
done:
  ret i32 0
}

; Keep the fixed allocation in an entry block. A conditional alloca
; requests LLVM's dynamic split-stack allocator even for a small frame at O0.
define internal i32 @__npk_once_slow(ptr %control, ptr %fn) noinline "split-stack" {
entry:
  %frame = alloca { ptr, ptr, ptr }, align 8
  %start = call i32 @__npk_once_enter(ptr %control, ptr %frame)
  %winner = icmp ne i32 %start, 0
  br i1 %winner, label %init, label %done
init:
  call void %fn()
  call void @__npk_once_complete()
  br label %done
done:
  ret i32 0
}

define void @__npk_cleanup_pop(i32 %run) "split-stack" {
entry:
  %slot = alloca ptr
  %fn = call ptr @__npk_cleanup_take(ptr %slot)
  %skip = icmp eq i32 %run, 0
  br i1 %skip, label %done, label %invoke
invoke:
  %arg = load ptr, ptr %slot
  call void %fn(ptr %arg)
  br label %done
done:
  ret void
}

define void @pthread_exit(ptr %value) noreturn "split-stack" {
entry:
  %cursor = alloca { i64, i64, ptr }, align 8
  store { i64, i64, ptr } zeroinitializer, ptr %cursor
  %argp = getelementptr { i64, i64, ptr }, ptr %cursor, i32 0, i32 2
  call void @__npk_cancel_finish()
  br label %cleanup
cleanup:
  %action_fn = call ptr @__npk_cleanup_take(ptr %argp)
  %empty = icmp eq ptr %action_fn, null
  br i1 %empty, label %destruct, label %run
run:
  %data = load ptr, ptr %argp
  call void %action_fn(ptr %data)
  br label %cleanup
destruct:
  call void @__npk_tls_dtors()
  br label %next
next:
  %fn = call ptr @__npk_key_pop(ptr %cursor)
  %done = icmp eq ptr %fn, null
  br i1 %done, label %retire, label %invoke
invoke:
  %arg = load ptr, ptr %argp
  call void %fn(ptr %arg)
  br label %next
retire:
  %release = load atomic ptr, ptr @__npk_account_hook acquire, align 8
  %unused = icmp eq ptr %release, null
  br i1 %unused, label %flush, label %accounts
accounts:
  call void %release()
  br label %flush
flush:
  call void @__npk_tcache_flush()
  %action = call i32 @__npk_retire(ptr %value)
  %last = icmp eq i32 %action, 2
  br i1 %last, label %process, label %task
process:
  call void @exit(i32 0)
  unreachable
task:
  call void @__npk_end(i32 %action)
  unreachable
}

declare i32 @__npk_fork_snapshot()

define internal void @run_hooks(i64 %count, i32 %phase) "split-stack" {
entry:
  br label %step
step:
  %index = phi i64 [0, %entry], [%next, %advance]
  %done = icmp eq i64 %index, %count
  br i1 %done, label %stop, label %lookup
lookup:
  %hook = call ptr @__npk_fork_hook(i64 %count, i64 %index, i32 %phase)
  %skip = icmp eq ptr %hook, null
  br i1 %skip, label %advance, label %invoke
invoke:
  call void %hook()
  br label %advance
advance:
  %next = add i64 %index, 1
  br label %step
stop:
  ret void
}

define i32 @fork() "split-stack" {
  %n = call i64 @__npk_fork_count()
  call void @run_hooks(i64 %n, i32 0)
  %mask = call i64 @__npk_fork_enter()
  %rc = call i32 @__npk_fork_snapshot()
  %slot = call ptr @__errno_location()
  %error = load i32, ptr %slot
  call void @__npk_fork_leave(i32 %rc, i64 %mask)
  %child = icmp eq i32 %rc, 0
  %phase = select i1 %child, i32 2, i32 1
  call void @run_hooks(i64 %n, i32 %phase)
  store i32 %error, ptr %slot
  ret i32 %rc
}

; One process has one identity. -1 leaves an ID unchanged.
define i32 @setuid(i32 %a) "split-stack" {
  %w0 = zext i32 %a to i64
  %rc = tail call i32 @__npk_identity(i32 105, i64 %w0, i64 0, i64 0)
  ret i32 %rc
}
define i32 @setreuid(i32 %a, i32 %b) "split-stack" {
  %w0 = zext i32 %a to i64
  %w1 = zext i32 %b to i64
  %rc = tail call i32 @__npk_identity(i32 113, i64 %w0, i64 %w1, i64 0)
  ret i32 %rc
}
define i32 @setresuid(i32 %a, i32 %b, i32 %c) "split-stack" {
  %w0 = zext i32 %a to i64
  %w1 = zext i32 %b to i64
  %w2 = zext i32 %c to i64
  %rc = tail call i32 @__npk_identity(i32 117, i64 %w0, i64 %w1, i64 %w2)
  ret i32 %rc
}
define i32 @seteuid(i32 %b) "split-stack" {
  %w1 = zext i32 %b to i64
  %rc = tail call i32 @__npk_identity(i32 117, i64 -1, i64 %w1, i64 -1)
  ret i32 %rc
}
define i32 @setgid(i32 %a) "split-stack" {
  %w0 = zext i32 %a to i64
  %rc = tail call i32 @__npk_identity(i32 106, i64 %w0, i64 0, i64 0)
  ret i32 %rc
}
define i32 @setregid(i32 %a, i32 %b) "split-stack" {
  %w0 = zext i32 %a to i64
  %w1 = zext i32 %b to i64
  %rc = tail call i32 @__npk_identity(i32 114, i64 %w0, i64 %w1, i64 0)
  ret i32 %rc
}
define i32 @setresgid(i32 %a, i32 %b, i32 %c) "split-stack" {
  %w0 = zext i32 %a to i64
  %w1 = zext i32 %b to i64
  %w2 = zext i32 %c to i64
  %rc = tail call i32 @__npk_identity(i32 119, i64 %w0, i64 %w1, i64 %w2)
  ret i32 %rc
}
define i32 @setegid(i32 %b) "split-stack" {
  %w1 = zext i32 %b to i64
  %rc = tail call i32 @__npk_identity(i32 119, i64 -1, i64 %w1, i64 -1)
  ret i32 %rc
}
define i32 @setgroups(i64 %n, ptr %list) "split-stack" {
  %p = ptrtoint ptr %list to i64
  %rc = tail call i32 @__npk_identity(i32 116, i64 %n, i64 %p, i64 0)
  ret i32 %rc
}
