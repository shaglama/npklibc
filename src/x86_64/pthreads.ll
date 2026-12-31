; Only the clone return boundary, indirect C calls and nonreturning exits
; need adapters. Ownership and decisions live in the Nitpick modules.
declare i64 @__npk_launch(ptr, ptr, ptr)
declare void @__npk_end(i32) noreturn
declare void @exit(i32) noreturn

define i32 @pthread_create(ptr %out, ptr %attr, ptr %fn, ptr %arg) "split-stack" {
entry:
  %tp = call ptr @__npk_prepare(ptr %attr)
  %failed = icmp eq ptr %tp, null
  br i1 %failed, label %again, label %launch
again:
  ret i32 11
launch:
  %tid = call i64 @__npk_launch(ptr %tp, ptr %fn, ptr %arg)
  %status = call i32 @__npk_publish(ptr %tp, i64 %tid, ptr %attr, ptr %out)
  ret i32 %status
}

define void @__npk_start(ptr %fn, ptr %arg) noreturn "split-stack" {
entry:
  %rc = call i32 @__npk_begin()
  %ok = icmp eq i32 %rc, 0
  br i1 %ok, label %run, label %cancel
cancel:
  call void @__npk_end(i32 0)
  unreachable
run:
  %value = call ptr %fn(ptr %arg)
  call void @pthread_exit(ptr %value)
  unreachable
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
; requests LLVM's dynamic split-stack allocator even for 16 bytes at O0.
define internal i32 @__npk_once_slow(ptr %control, ptr %fn) noinline "split-stack" {
entry:
  %frame = alloca { ptr, ptr }, align 8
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

define void @pthread_exit(ptr %value) noreturn "split-stack" {
entry:
  %cursor = alloca { i64, i64, ptr }, align 8
  store { i64, i64, ptr } zeroinitializer, ptr %cursor
  %argp = getelementptr { i64, i64, ptr }, ptr %cursor, i32 0, i32 2
  call void @__npk_once_abandon()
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
