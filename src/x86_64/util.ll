; SysV returns pairs of long in rax and rdx.
@llabs = alias i64 (i64), ptr @labs
@imaxabs = alias i64 (i64), ptr @labs
@lldiv = alias { i64, i64 } (i64, i64), ptr @ldiv
@imaxdiv = alias { i64, i64 } (i64, i64), ptr @ldiv
@ffsll = alias i32 (i64), ptr @ffsl
@be16toh = alias i16 (i16), ptr @htobe16
@be32toh = alias i32 (i32), ptr @htobe32
@be64toh = alias i64 (i64), ptr @htobe64
@le16toh = alias i16 (i16), ptr @htole16
@le32toh = alias i32 (i32), ptr @htole32
@le64toh = alias i64 (i64), ptr @htole64

define { i64, i64 } @ldiv(i64 %n, i64 %d) "split-stack" {
  %slot = alloca i64
  %q = call i64 @__npk_quotient(i64 %n, i64 %d, ptr %slot)
  %r = load i64, ptr %slot
  %pair = insertvalue { i64, i64 } poison, i64 %q, 0
  %result = insertvalue { i64, i64 } %pair, i64 %r, 1
  ret { i64, i64 } %result
}

; Nitpick chooses addresses and maintains search / sort state. Only these
; two indirect calls use the foreign comparator's calling convention.
define void @qsort(ptr %base, i64 %n, i64 %width, ptr %compare) "split-stack" {
entry:
  %state = alloca [7 x i64]
  %right = getelementptr i64, ptr %state, i64 1
  %phase = getelementptr i64, ptr %state, i64 6
  store i64 0, ptr %phase
  br label %step
step:
  %prior = phi i32 [ 0, %entry ], [ %order, %ask ]
  %more = call i32 @__npk_sort_step(ptr %state, ptr %base, i64 %n, i64 %width, i32 %prior)
  %done = icmp eq i32 %more, 0
  br i1 %done, label %finish, label %ask
ask:
  %a = load ptr, ptr %state
  %b = load ptr, ptr %right
  %order = call i32 %compare(ptr %a, ptr %b)
  br label %step
finish:
  ret void
}

define ptr @bsearch(ptr %key, ptr %base, i64 %n, i64 %width, ptr %compare) "split-stack" {
entry:
  %state = alloca [7 x i64]
  %right = getelementptr i64, ptr %state, i64 1
  %phase = getelementptr i64, ptr %state, i64 6
  store i64 0, ptr %phase
  br label %step
step:
  %prior = phi i32 [ 0, %entry ], [ %order, %ask ]
  %more = call i32 @__npk_find_step(ptr %state, ptr %key, ptr %base, i64 %n, i64 %width, i32 %prior)
  %a = load ptr, ptr %state
  %done = icmp eq i32 %more, 0
  br i1 %done, label %finish, label %ask
ask:
  %b = load ptr, ptr %right
  %order = call i32 %compare(ptr %a, ptr %b)
  br label %step
finish:
  ret ptr %a
}
