; Call registered C functions only after removing them from the list. An
; atexit handler ignores the argument, which belongs to C++ destructors.
declare i32 @fflush(ptr)
declare void @__npk_tls_dtors()
declare void @__npk_fini()
declare void @_Exit(i32) noreturn

define internal void @drain(ptr %list, i32 %code) noreturn "split-stack" {
entry:
  %slot = alloca ptr
  br label %next
next:
  %callback = call ptr @__npk_pop(ptr %slot, ptr %list)
  %done = icmp eq ptr %callback, null
  br i1 %done, label %stop, label %invoke
invoke:
  %object = load ptr, ptr %slot
  call void %callback(ptr %object)
  br label %next
stop:
  %normal_exit = icmp eq ptr %list, @normal
  br i1 %normal_exit, label %flush, label %immediate
flush:
  call void @__npk_fini()
  call i32 @fflush(ptr null)
  br label %immediate
immediate:
  call void @_Exit(i32 %code)
  unreachable
}

define void @exit(i32 %code) noreturn "split-stack" {
  call void @__npk_exit_begin()
  call void @__npk_tls_dtors()
  call void @drain(ptr @normal, i32 %code)
  unreachable
}

define void @quick_exit(i32 %code) noreturn "split-stack" {
  call void @drain(ptr @quick, i32 %code)
  unreachable
}
