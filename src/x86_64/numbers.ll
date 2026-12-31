; x87 return and finite scaling. Nitpick supplies the unsigned significand,
; signed exponent, radix and sign. No host math runtime is linked.
define x86_fp80 @strtold(ptr %s, ptr %end) "split-stack" {
entry:
  %info = alloca [3 x i64], align 8
  %digits = call i64 @__npk_fp_prefix(ptr %s, ptr %end, ptr %info)
  %power = load i64, ptr %info
  %bptr = getelementptr i64, ptr %info, i64 1
  %sptr = getelementptr i64, ptr %info, i64 2
  %base = load i64, ptr %bptr
  %sign = load i64, ptr %sptr
  %initial = uitofp i64 %digits to x86_fp80
  %factor = sitofp i64 %base to x86_fp80
  %divide = icmp slt i64 %power, 0
  br label %scale
scale:
  %e = phi i64 [ %power, %entry ], [ %next, %step ]
  %v = phi x86_fp80 [ %initial, %entry ], [ %x, %step ]
  %done = icmp eq i64 %e, 0
  br i1 %done, label %check, label %choose
choose:
  br i1 %divide, label %down, label %up
down:
  %q = fdiv x86_fp80 %v, %factor
  br label %step
up:
  %p = fmul x86_fp80 %v, %factor
  br label %step
step:
  %x = phi x86_fp80 [ %q, %down ], [ %p, %up ]
  %delta = select i1 %divide, i64 1, i64 -1
  %next = add i64 %e, %delta
  br label %scale
check:
  %bits = bitcast x86_fp80 %v to i80
  %exponent = lshr i80 %bits, 64
  %large = icmp eq i80 %exponent, 32767
  %small = icmp eq i80 %exponent, 0
  %nonzero = icmp ne i64 %digits, 0
  %under = and i1 %nonzero, %small
  %range = or i1 %under, %large
  br i1 %range, label %error, label %finish
error:
  %slot = call ptr @__errno_location()
  store i32 34, ptr %slot
  br label %finish
finish:
  %neg = icmp ne i64 %sign, 0
  %negative = fneg x86_fp80 %v
  %value = select i1 %neg, x86_fp80 %negative, x86_fp80 %v
  ret x86_fp80 %value
}
