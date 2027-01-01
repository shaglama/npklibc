; The only callbacks across this boundary are validated ELF init/fini
; functions. Keep the actual caller PC for RUNPATH and RTLD_NEXT.
declare ptr @llvm.returnaddress(i32 immarg)
@environ = external global ptr
@dl_oom = internal constant [14 x i8] c"out of memory\00"

define ptr @dlerror() "split-stack" {
  %s = call ptr @__npk_dlerror()
  %oom = icmp eq ptr %s, inttoptr (i64 -1 to ptr)
  %p = select i1 %oom, ptr @dl_oom, ptr %s
  ret ptr %p
}

define internal i64 @module_call(i64 %op, ptr %arg, i64 %extra, ptr %pc) "split-stack" {
  %request = alloca [7 x i64], align 8
  store [7 x i64] zeroinitializer, ptr %request
  %value = ptrtoint ptr %arg to i64
  %opening = icmp eq i64 %op, 1
  br label %next
next:
  %fn = call ptr @__npk_dl_step(i64 %op, i64 %value, i64 %extra, ptr %pc, ptr %request)
  %done = icmp eq ptr %fn, null
  br i1 %done, label %finish, label %dispatch
dispatch:
  br i1 %opening, label %init, label %fini
init:
  %location = getelementptr i64, ptr %request, i64 1
  %args = load ptr, ptr %location
  %argc = load i32, ptr %args
  %argv = getelementptr i64, ptr %args, i64 1
  %env = load ptr, ptr @environ
  call void %fn(i32 %argc, ptr %argv, ptr %env)
  br label %next
fini:
  call void %fn()
  br label %next
finish:
  %answer = load i64, ptr %request
  ret i64 %answer
}

define ptr @dlopen(ptr %path, i32 %mode) noinline "split-stack" {
  %pc = call ptr @llvm.returnaddress(i32 0)
  %wide = zext i32 %mode to i64
  %rc = call i64 @module_call(i64 1, ptr %path, i64 %wide, ptr %pc)
  %p = inttoptr i64 %rc to ptr
  ret ptr %p
}

define ptr @dlsym(ptr %handle, ptr %symbol) noinline "split-stack" {
  %pc = call ptr @llvm.returnaddress(i32 0)
  %name = ptrtoint ptr %symbol to i64
  %rc = call i64 @module_call(i64 2, ptr %handle, i64 %name, ptr %pc)
  %p = inttoptr i64 %rc to ptr
  ret ptr %p
}

define i32 @dlclose(ptr %handle) "split-stack" {
  %rc = call i64 @module_call(i64 3, ptr %handle, i64 0, ptr null)
  %status = trunc i64 %rc to i32
  ret i32 %status
}
