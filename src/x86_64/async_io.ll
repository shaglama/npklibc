; Nitpick owns request queues, list cursors, status and wakeups. These
; adapters bridge pthread entry points and indirect C notifications.
@io_attr = internal constant [5 x i64] [i64 0, i64 8388608, i64 4096, i64 1, i64 0]

define internal ptr @aio_notify(ptr %p) "split-stack" {
  %out = alloca i64
  %fn = call ptr @__npk_aio_invoke(ptr %p, ptr %out)
  %v = load i64, ptr %out
  call void %fn(i64 %v)
  ret ptr null
}

define internal void @deliver(ptr %out) "split-stack" {
  %attr = alloca [5 x i64], align 8
  %discard = alloca i64
  br label %next
next:
  %p = load ptr, ptr %out
  %empty = icmp eq ptr %p, null
  br i1 %empty, label %done, label %dispatch
dispatch:
  %kind = call i32 @__npk_aio_dispatch(ptr %p, ptr %out, ptr %attr)
  %thread = icmp ne i32 %kind, 0
  br i1 %thread, label %start, label %next
start:
  %rc = call i32 @start_detached(ptr %attr, ptr @aio_notify, ptr %p)
  %started = icmp eq i32 %rc, 0
  br i1 %started, label %next, label %release
release:
  call ptr @__npk_aio_invoke(ptr %p, ptr %discard)
  br label %next
done:
  ret void
}

define internal ptr @aio_worker(ptr %arg) "split-stack" {
  %slot = ptrtoint ptr %arg to i64
  %out = alloca ptr
  store ptr null, ptr %out
  br label %work
work:
  %more = call i32 @__npk_aio_work(i64 %slot, ptr %out)
  %idle = icmp eq i32 %more, 0
  br i1 %idle, label %done, label %notify
notify:
  call void @deliver(ptr %out)
  br label %work
done:
  ret ptr null
}

define internal i32 @submit(ptr %cb, i32 %op, ptr %group) "split-stack" {
  %rc = call i32 @__npk_aio_enqueue(ptr %cb, i32 %op, ptr %group, i32 0, i32 0)
  %need = icmp sgt i32 %rc, 0
  br i1 %need, label %start, label %done
start:
  %slot = inttoptr i32 %rc to ptr
  %code = call i32 @start_detached(ptr @io_attr, ptr @aio_worker, ptr %slot)
  %status = call i32 @__npk_aio_enqueue(ptr %cb, i32 %op, ptr %group, i32 %rc, i32 %code)
  ret i32 %status
done:
  ret i32 %rc
}

define i32 @aio_read(ptr %cb) "split-stack" {
  %rc = call i32 @submit(ptr %cb, i32 0, ptr null)
  ret i32 %rc
}
define i32 @aio_write(ptr %cb) "split-stack" {
  %rc = call i32 @submit(ptr %cb, i32 1, ptr null)
  ret i32 %rc
}
define i32 @aio_fsync(i32 %op, ptr %cb) "split-stack" {
  %valid = icmp sgt i32 %op, 1
  %sync = select i1 %valid, i32 %op, i32 -1
  %rc = call i32 @submit(ptr %cb, i32 %sync, ptr null)
  ret i32 %rc
}
define i32 @aio_cancel(i32 %file, ptr %cb) "split-stack" {
  %out = alloca ptr
  store ptr null, ptr %out
  %rc = call i32 @__npk_aio_cancel(i32 %file, ptr %cb, ptr %out)
  call void @deliver(ptr %out)
  ret i32 %rc
}

define i32 @lio_listio(i32 %mode, ptr %list, i32 %n, ptr %event) "split-stack" {
  %op = alloca i32
  %out = alloca ptr
  store ptr null, ptr %out
  %group = call ptr @__npk_aio_list(i32 %mode, ptr %list, i32 %n, ptr %event)
  %bad = icmp eq ptr %group, null
  br i1 %bad, label %failed, label %next
failed:
  ret i32 -1
next:
  %prev = phi i32 [0, %0], [%status, %queue]
  %cb = call ptr @__npk_aio_next(ptr %group, i32 %prev, ptr %op)
  %end = icmp eq ptr %cb, null
  br i1 %end, label %finish, label %queue
queue:
  %code = load i32, ptr %op
  %status = call i32 @submit(ptr %cb, i32 %code, ptr %group)
  br label %next
finish:
  %rc = call i32 @__npk_aio_end(ptr %group, ptr %out)
  call void @deliver(ptr %out)
  ret i32 %rc
}
