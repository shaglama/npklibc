; One masked helper serves each SIGEV_THREAD timer. Expirations reuse the
; asynchronous I/O notification thread and its argument page.
define i32 @timer_create(i32 %clock, ptr %event, ptr %out) "split-stack" {
  %held = alloca ptr
  %rc = call i32 @__npk_timer_begin(i32 %clock, ptr %event, ptr %out, ptr %held)
  %helper = icmp eq i32 %rc, 1
  br i1 %helper, label %start, label %done
start:
  %p = load ptr, ptr %held
  %err = call i32 @start_detached(ptr @io_attr, ptr @timer_helper, ptr %p)
  %result = call i32 @__npk_timer_finish(i32 %clock, ptr %p, ptr %out, i32 %err)
  ret i32 %result
done:
  ret i32 %rc
}

define internal ptr @timer_helper(ptr %timer) "split-stack" {
  %attr = alloca [5 x i64], align 8
  %discard = alloca i64
  br label %next
next:
  %notice = call ptr @__npk_timer_wait(ptr %timer, ptr %attr)
  %stop = icmp eq ptr %notice, null
  br i1 %stop, label %done, label %fire
fire:
  %rc = call i32 @start_detached(ptr %attr, ptr @aio_notify, ptr %notice)
  %started = icmp eq i32 %rc, 0
  br i1 %started, label %next, label %release
release:
  %lost = call ptr @__npk_aio_invoke(ptr %notice, ptr %discard)
  br label %next
done:
  ret ptr null
}
