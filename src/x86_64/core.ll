; A negative result pauses expansion for an optional foreign callback.
; Keep the Nitpick cursor live until glob_step cleans up on every exit.
define i32 @glob(ptr %pattern, i32 %flags, ptr %callback, ptr %out) "split-stack" {
entry:
  %state = alloca [16 x i64], align 8
  store [16 x i64] zeroinitializer, ptr %state, align 8
  %code = getelementptr i64, ptr %state, i64 1
  %skip = icmp eq ptr %callback, null
  br label %step
step:
  %stop = phi i32 [ 0, %entry ], [ 0, %problem ], [ %answer, %ask ]
  %rc = call i32 @__npk_glob_step(ptr %state, ptr %pattern, i32 %flags, ptr %out, i32 %stop)
  %pause = icmp slt i32 %rc, 0
  br i1 %pause, label %problem, label %done
problem:
  br i1 %skip, label %step, label %ask
ask:
  %path = load ptr, ptr %state
  %err = load i32, ptr %code
  %answer = call i32 %callback(ptr %path, i32 %err)
  br label %step
done:
  ret i32 %rc
}
