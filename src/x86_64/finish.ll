; Call registered C functions only after removing them from the list.
declare void @_Exit(i32) noreturn

define internal void @drain(ptr %list, i32 %code) noreturn "split-stack" {
entry:
  br label %next
next:
  %callback = call ptr @__npk_pop(ptr %list)
  %done = icmp eq ptr %callback, null
  br i1 %done, label %stop, label %invoke
invoke:
  call void %callback()
  br label %next
stop:
  call void @_Exit(i32 %code)
  unreachable
}

define void @exit(i32 %code) noreturn "split-stack" {
  call void @drain(ptr @normal, i32 %code)
  unreachable
}

define void @quick_exit(i32 %code) noreturn "split-stack" {
  call void @drain(ptr @quick, i32 %code)
  unreachable
}
