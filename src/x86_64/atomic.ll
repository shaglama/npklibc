; SysV returns a boolean in AL and a 16-byte integer in RDX:RAX.
; All fallback operations use the same Nitpick lock table and stronger
; sequential consistency even when the caller permits a weaker order.
; Let --gc-sections drop the table for callers using only native atomics.
@atomic_locks = internal global [4096 x i8] zeroinitializer, section ".bss.npk.atomic_locks", align 64

define zeroext i1 @__atomic_is_lock_free(i64 %n, ptr %p) "split-stack" {
  %native = call i32 @__npk_atomic_native(i64 %n, ptr %p)
  %ok = icmp ne i32 %native, 0
  ret i1 %ok
}

define zeroext i1 @__atomic_compare_exchange(i64 %n, ptr %p, ptr %old, ptr %new, i32 %yes, i32 %no) "split-stack" {
  %result = call i32 @__npk_atomic_compare(i64 %n, ptr %p, ptr %old, ptr %new)
  %ok = icmp ne i32 %result, 0
  ret i1 %ok
}

define i128 @__atomic_load_16(ptr %p, i32 %order) "split-stack" {
  %out = alloca i128, align 16
  call void @__atomic_load(i64 16, ptr %p, ptr %out, i32 %order)
  %result = load i128, ptr %out, align 16
  ret i128 %result
}

define void @__atomic_store_16(ptr %p, i128 %v, i32 %order) "split-stack" {
  %in = alloca i128, align 16
  store i128 %v, ptr %in, align 16
  call void @__atomic_store(i64 16, ptr %p, ptr %in, i32 %order)
  ret void
}

define i128 @__atomic_exchange_16(ptr %p, i128 %v, i32 %order) "split-stack" {
  %buf = alloca i128, align 16
  store i128 %v, ptr %buf, align 16
  call void @__atomic_exchange(i64 16, ptr %p, ptr %buf, ptr %buf, i32 %order)
  %result = load i128, ptr %buf, align 16
  ret i128 %result
}

define zeroext i1 @__atomic_compare_exchange_16(ptr %p, ptr %old, i128 %v, i32 %yes, i32 %no) "split-stack" {
  %in = alloca i128, align 16
  store i128 %v, ptr %in, align 16
  %ok = call i1 @__atomic_compare_exchange(i64 16, ptr %p, ptr %old, ptr %in, i32 %yes, i32 %no)
  ret i1 %ok
}
