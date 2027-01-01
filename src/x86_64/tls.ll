; Register with the same module retention policy in both entry points.
@__cxa_thread_atexit = alias i32 (ptr, ptr, ptr), ptr @__cxa_thread_atexit_impl

; Pop before calling. A destructor may register more objects or call exit.
define void @__npk_tls_dtors() "split-stack" {
entry:
  %arg = alloca ptr, align 8
  br label %next
next:
  %fn = call ptr @__npk_tls_pop(ptr %arg)
  %done = icmp eq ptr %fn, null
  br i1 %done, label %stop, label %invoke
invoke:
  %value = load ptr, ptr %arg
  call void %fn(ptr %value)
  br label %next
stop:
  ret void
}
