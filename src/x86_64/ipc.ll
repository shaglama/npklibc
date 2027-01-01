declare void @llvm.va_start.p0(ptr)
declare void @llvm.va_end.p0(ptr)

define ptr @sem_open(ptr %name, i32 %flags, ...) null_pointer_is_valid {
  %create = and i32 %flags, 64
  %extra = icmp ne i32 %create, 0
  br i1 %extra, label %args, label %existing
args:
  %v = alloca [24 x i8], align 16
  call void @llvm.va_start.p0(ptr %v)
  %mode = va_arg ptr %v, i32
  %arg = va_arg ptr %v, i32
  call void @llvm.va_end.p0(ptr %v)
  %new = call ptr @__npk_sem_open(ptr %name, i32 %flags, i32 %mode, i32 %arg)
  ret ptr %new
existing:
  %old = call ptr @__npk_sem_open(ptr %name, i32 %flags, i32 0, i32 0)
  ret ptr %old
}

define i32 @mq_open(ptr %name, i32 %flags, ...) null_pointer_is_valid {
  %create = and i32 %flags, 64
  %extra = icmp ne i32 %create, 0
  br i1 %extra, label %args, label %existing
args:
  %v = alloca [24 x i8], align 16
  call void @llvm.va_start.p0(ptr %v)
  %mode = va_arg ptr %v, i32
  %arg = va_arg ptr %v, ptr
  call void @llvm.va_end.p0(ptr %v)
  %new = call i32 @__npk_mq_open(ptr %name, i32 %flags, i32 %mode, ptr %arg)
  ret i32 %new
existing:
  %old = call i32 @__npk_mq_open(ptr %name, i32 %flags, i32 0, ptr null)
  ret i32 %old
}

define i32 @mq_notify(i32 %mq, ptr %event) "split-stack" {
  %req = alloca [3 x i64], align 8
  %attr = alloca [5 x i64], align 8
  %rc = call i32 @__npk_mq_register(i32 %mq, ptr %event, ptr %req, ptr %attr)
  %thread = icmp eq i32 %rc, 1
  br i1 %thread, label %listen, label %done
listen:
  %err = call i32 @start_detached(ptr %attr, ptr @mq_listener, ptr %req)
  %result = call i32 @__npk_mq_ready(ptr %req, i32 %err)
  ret i32 %result
done:
  ret i32 %rc
}

define internal ptr @mq_listener(ptr %arg) "split-stack" {
  %out = alloca i64
  %fn = call ptr @__npk_mq_listen(ptr %arg, ptr %out)
  %notify = icmp ne ptr %fn, null
  br i1 %notify, label %fire, label %done
fire:
  %value = load i64, ptr %out
  call void %fn(i64 %value)
  br label %done
done:
  ret ptr null
}

define internal i32 @start_detached(ptr %attr, ptr %fn, ptr %arg) "split-stack" {
  %id = alloca i64
  %mask = call i64 @__npk_worker_mask()
  %err = call i32 @pthread_create(ptr %id, ptr %attr, ptr %fn, ptr %arg)
  call void @__npk_worker_restore(i64 %mask)
  ret i32 %err
}
