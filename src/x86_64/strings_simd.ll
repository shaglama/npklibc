; Baseline x86-64 SSE2 and runtime-dispatched AVX2+BMI1 string routines.
; Self-contained (no calls into bytes.o) and strictly page-guard safe:
; every single-pointer scan uses aligned loads within the caller's 4096-byte
; page, and dual-pointer comparisons check both page offsets before any vector load.

@__npk_cpu_caps = external global i32

declare i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8>)
declare i32 @llvm.x86.avx2.pmovmskb(<32 x i8>)
declare <16 x i8> @llvm.umin.v16i8(<16 x i8>, <16 x i8>)
declare <32 x i8> @llvm.umin.v32i8(<32 x i8>, <32 x i8>)
declare i32 @llvm.cttz.i32(i32, i1 immarg)
declare i32 @llvm.ctlz.i32(i32, i1 immarg)
declare i64 @llvm.umax.i64(i64, i64)
declare i64 @llvm.umin.i64(i64, i64)

define internal i32 @__npk_str_detect_cpu() noinline "no-builtins" null_pointer_is_valid {
entry:
  %l0 = call { i32, i32, i32, i32 } asm "cpuid", "={ax},={bx},={cx},={dx},{ax},{cx}"(i32 0, i32 0)
  %maxleaf = extractvalue { i32, i32, i32, i32 } %l0, 0
  %has7 = icmp uge i32 %maxleaf, 7
  br i1 %has7, label %leaf1, label %store_base

leaf1:
  %l1 = call { i32, i32, i32, i32 } asm "cpuid", "={ax},={bx},={cx},={dx},{ax},{cx}"(i32 1, i32 0)
  %ecx1 = extractvalue { i32, i32, i32, i32 } %l1, 2
  %osx_avx = and i32 %ecx1, 402653184
  %can_xgetbv = icmp eq i32 %osx_avx, 402653184
  br i1 %can_xgetbv, label %do_xgetbv, label %leaf7

do_xgetbv:
  %xcr = call { i32, i32 } asm ".byte 0x0f, 0x01, 0xd0", "={ax},={dx},{cx}"(i32 0)
  %xlo = extractvalue { i32, i32 } %xcr, 0
  %ymm_bits = and i32 %xlo, 6
  %os_ymm = icmp eq i32 %ymm_bits, 6
  br label %leaf7

leaf7:
  %ymm_ok = phi i1 [ false, %leaf1 ], [ %os_ymm, %do_xgetbv ]
  %l7 = call { i32, i32, i32, i32 } asm "cpuid", "={ax},={bx},={cx},={dx},{ax},{cx}"(i32 7, i32 0)
  %ebx7 = extractvalue { i32, i32, i32, i32 } %l7, 1
  %ab = and i32 %ebx7, 40
  %hw_avx2 = icmp eq i32 %ab, 40
  %use_avx2 = and i1 %ymm_ok, %hw_avx2
  %b_avx2 = select i1 %use_avx2, i32 2, i32 0
  %erms_bit = and i32 %ebx7, 512
  %has_erms = icmp ne i32 %erms_bit, 0
  %b_erms = select i1 %has_erms, i32 4, i32 0
  %c0 = or i32 1, %b_avx2
  %caps = or i32 %c0, %b_erms
  store atomic i32 %caps, ptr @__npk_cpu_caps monotonic, align 4
  ret i32 %caps

store_base:
  store atomic i32 1, ptr @__npk_cpu_caps monotonic, align 4
  ret i32 1
}

; ---------- Local copy / zero-fill helpers for strcpy / strncpy / strxfrm ----------

define internal void @__npk_str_copy_sse2(ptr %dst, ptr %src, i64 %n) noinline "no-builtins" null_pointer_is_valid {
entry:
  %le64 = icmp ule i64 %n, 64
  br i1 %le64, label %sz64, label %large

sz64:
  %v0 = load <16 x i8>, ptr %src, align 1
  %s1 = getelementptr i8, ptr %src, i64 16
  %v1 = load <16 x i8>, ptr %s1, align 1
  %o2 = sub i64 %n, 32
  %s2 = getelementptr i8, ptr %src, i64 %o2
  %v2 = load <16 x i8>, ptr %s2, align 1
  %o3 = sub i64 %n, 16
  %s3 = getelementptr i8, ptr %src, i64 %o3
  %v3 = load <16 x i8>, ptr %s3, align 1
  store <16 x i8> %v0, ptr %dst, align 1
  %d1 = getelementptr i8, ptr %dst, i64 16
  store <16 x i8> %v1, ptr %d1, align 1
  %d2 = getelementptr i8, ptr %dst, i64 %o2
  store <16 x i8> %v2, ptr %d2, align 1
  %d3 = getelementptr i8, ptr %dst, i64 %o3
  store <16 x i8> %v3, ptr %d3, align 1
  ret void

large:
  %head = load <16 x i8>, ptr %src, align 1
  store <16 x i8> %head, ptr %dst, align 1
  %di = ptrtoint ptr %dst to i64
  %mis = and i64 %di, 15
  %adv = sub i64 16, %mis
  %d0 = getelementptr i8, ptr %dst, i64 %adv
  %s0 = getelementptr i8, ptr %src, i64 %adv
  %rem0 = sub i64 %n, %adv
  %has64 = icmp uge i64 %rem0, 64
  br i1 %has64, label %loop64, label %tail

loop64:
  %dp = phi ptr [ %d0, %large ], [ %dn, %loop64 ]
  %sp = phi ptr [ %s0, %large ], [ %sn, %loop64 ]
  %rem = phi i64 [ %rem0, %large ], [ %remn, %loop64 ]
  %l0 = load <16 x i8>, ptr %sp, align 1
  %sp1 = getelementptr i8, ptr %sp, i64 16
  %l1 = load <16 x i8>, ptr %sp1, align 1
  %sp2 = getelementptr i8, ptr %sp, i64 32
  %l2 = load <16 x i8>, ptr %sp2, align 1
  %sp3 = getelementptr i8, ptr %sp, i64 48
  %l3 = load <16 x i8>, ptr %sp3, align 1
  store <16 x i8> %l0, ptr %dp, align 16
  %dp1 = getelementptr i8, ptr %dp, i64 16
  store <16 x i8> %l1, ptr %dp1, align 16
  %dp2 = getelementptr i8, ptr %dp, i64 32
  store <16 x i8> %l2, ptr %dp2, align 16
  %dp3 = getelementptr i8, ptr %dp, i64 48
  store <16 x i8> %l3, ptr %dp3, align 16
  %dn = getelementptr i8, ptr %dp, i64 64
  %sn = getelementptr i8, ptr %sp, i64 64
  %remn = sub i64 %rem, 64
  %more = icmp uge i64 %remn, 64
  br i1 %more, label %loop64, label %tail

tail:
  %t0o = sub i64 %n, 64
  %t1o = sub i64 %n, 48
  %t2o = sub i64 %n, 32
  %t3o = sub i64 %n, 16
  %ts0 = getelementptr i8, ptr %src, i64 %t0o
  %ts1 = getelementptr i8, ptr %src, i64 %t1o
  %ts2 = getelementptr i8, ptr %src, i64 %t2o
  %ts3 = getelementptr i8, ptr %src, i64 %t3o
  %tv0 = load <16 x i8>, ptr %ts0, align 1
  %tv1 = load <16 x i8>, ptr %ts1, align 1
  %tv2 = load <16 x i8>, ptr %ts2, align 1
  %tv3 = load <16 x i8>, ptr %ts3, align 1
  %td0 = getelementptr i8, ptr %dst, i64 %t0o
  %td1 = getelementptr i8, ptr %dst, i64 %t1o
  %td2 = getelementptr i8, ptr %dst, i64 %t2o
  %td3 = getelementptr i8, ptr %dst, i64 %t3o
  store <16 x i8> %tv0, ptr %td0, align 1
  store <16 x i8> %tv1, ptr %td1, align 1
  store <16 x i8> %tv2, ptr %td2, align 1
  store <16 x i8> %tv3, ptr %td3, align 1
  ret void
}

define internal void @__npk_str_copy_avx2(ptr %dst, ptr %src, i64 %n) noinline "target-features"="+avx2,+bmi" "no-builtins" null_pointer_is_valid {
entry:
  %le64 = icmp ule i64 %n, 64
  br i1 %le64, label %sz64, label %chk128

sz64:
  %v0 = load <32 x i8>, ptr %src, align 1
  %o1 = sub i64 %n, 32
  %s1 = getelementptr i8, ptr %src, i64 %o1
  %v1 = load <32 x i8>, ptr %s1, align 1
  store <32 x i8> %v0, ptr %dst, align 1
  %d1 = getelementptr i8, ptr %dst, i64 %o1
  store <32 x i8> %v1, ptr %d1, align 1
  ret void

chk128:
  %le128 = icmp ule i64 %n, 128
  br i1 %le128, label %sz128, label %large

sz128:
  %w0 = load <32 x i8>, ptr %src, align 1
  %ws1 = getelementptr i8, ptr %src, i64 32
  %w1 = load <32 x i8>, ptr %ws1, align 1
  %wo2 = sub i64 %n, 64
  %ws2 = getelementptr i8, ptr %src, i64 %wo2
  %w2 = load <32 x i8>, ptr %ws2, align 1
  %wo3 = sub i64 %n, 32
  %ws3 = getelementptr i8, ptr %src, i64 %wo3
  %w3 = load <32 x i8>, ptr %ws3, align 1
  store <32 x i8> %w0, ptr %dst, align 1
  %wd1 = getelementptr i8, ptr %dst, i64 32
  store <32 x i8> %w1, ptr %wd1, align 1
  %wd2 = getelementptr i8, ptr %dst, i64 %wo2
  store <32 x i8> %w2, ptr %wd2, align 1
  %wd3 = getelementptr i8, ptr %dst, i64 %wo3
  store <32 x i8> %w3, ptr %wd3, align 1
  ret void

large:
  %head = load <32 x i8>, ptr %src, align 1
  store <32 x i8> %head, ptr %dst, align 1
  %di = ptrtoint ptr %dst to i64
  %mis = and i64 %di, 31
  %adv = sub i64 32, %mis
  %d0 = getelementptr i8, ptr %dst, i64 %adv
  %s0 = getelementptr i8, ptr %src, i64 %adv
  %rem0 = sub i64 %n, %adv
  %has128 = icmp uge i64 %rem0, 128
  br i1 %has128, label %loop128, label %tail

loop128:
  %dp = phi ptr [ %d0, %large ], [ %dn, %loop128 ]
  %sp = phi ptr [ %s0, %large ], [ %sn, %loop128 ]
  %rem = phi i64 [ %rem0, %large ], [ %remn, %loop128 ]
  %l0 = load <32 x i8>, ptr %sp, align 1
  %sp1 = getelementptr i8, ptr %sp, i64 32
  %l1 = load <32 x i8>, ptr %sp1, align 1
  %sp2 = getelementptr i8, ptr %sp, i64 64
  %l2 = load <32 x i8>, ptr %sp2, align 1
  %sp3 = getelementptr i8, ptr %sp, i64 96
  %l3 = load <32 x i8>, ptr %sp3, align 1
  store <32 x i8> %l0, ptr %dp, align 32
  %dp1 = getelementptr i8, ptr %dp, i64 32
  store <32 x i8> %l1, ptr %dp1, align 32
  %dp2 = getelementptr i8, ptr %dp, i64 64
  store <32 x i8> %l2, ptr %dp2, align 32
  %dp3 = getelementptr i8, ptr %dp, i64 96
  store <32 x i8> %l3, ptr %dp3, align 32
  %dn = getelementptr i8, ptr %dp, i64 128
  %sn = getelementptr i8, ptr %sp, i64 128
  %remn = sub i64 %rem, 128
  %more = icmp uge i64 %remn, 128
  br i1 %more, label %loop128, label %tail

tail:
  %t0o = sub i64 %n, 128
  %t1o = sub i64 %n, 96
  %t2o = sub i64 %n, 64
  %t3o = sub i64 %n, 32
  %ts0 = getelementptr i8, ptr %src, i64 %t0o
  %ts1 = getelementptr i8, ptr %src, i64 %t1o
  %ts2 = getelementptr i8, ptr %src, i64 %t2o
  %ts3 = getelementptr i8, ptr %src, i64 %t3o
  %tv0 = load <32 x i8>, ptr %ts0, align 1
  %tv1 = load <32 x i8>, ptr %ts1, align 1
  %tv2 = load <32 x i8>, ptr %ts2, align 1
  %tv3 = load <32 x i8>, ptr %ts3, align 1
  %td0 = getelementptr i8, ptr %dst, i64 %t0o
  %td1 = getelementptr i8, ptr %dst, i64 %t1o
  %td2 = getelementptr i8, ptr %dst, i64 %t2o
  %td3 = getelementptr i8, ptr %dst, i64 %t3o
  store <32 x i8> %tv0, ptr %td0, align 1
  store <32 x i8> %tv1, ptr %td1, align 1
  store <32 x i8> %tv2, ptr %td2, align 1
  store <32 x i8> %tv3, ptr %td3, align 1
  ret void
}

define internal void @__npk_str_copy(ptr %dst, ptr %src, i64 %n, i32 %caps) "no-builtins" null_pointer_is_valid {
entry:
  %gt32 = icmp ugt i64 %n, 32
  br i1 %gt32, label %large, label %le32

le32:
  %gt16 = icmp ugt i64 %n, 16
  br i1 %gt16, label %sz32, label %le16

sz32:
  %v0 = load <16 x i8>, ptr %src, align 1
  %o1 = sub i64 %n, 16
  %s1 = getelementptr i8, ptr %src, i64 %o1
  %v1 = load <16 x i8>, ptr %s1, align 1
  store <16 x i8> %v0, ptr %dst, align 1
  %d1 = getelementptr i8, ptr %dst, i64 %o1
  store <16 x i8> %v1, ptr %d1, align 1
  ret void

le16:
  %ge8 = icmp uge i64 %n, 8
  br i1 %ge8, label %sz16, label %lt8

sz16:
  %q0 = load i64, ptr %src, align 1
  %qo = sub i64 %n, 8
  %qs = getelementptr i8, ptr %src, i64 %qo
  %q1 = load i64, ptr %qs, align 1
  store i64 %q0, ptr %dst, align 1
  %qd = getelementptr i8, ptr %dst, i64 %qo
  store i64 %q1, ptr %qd, align 1
  ret void

lt8:
  %ge4 = icmp uge i64 %n, 4
  br i1 %ge4, label %sz7, label %lt4

sz7:
  %w0 = load i32, ptr %src, align 1
  %wo = sub i64 %n, 4
  %ws = getelementptr i8, ptr %src, i64 %wo
  %w1 = load i32, ptr %ws, align 1
  store i32 %w0, ptr %dst, align 1
  %wd = getelementptr i8, ptr %dst, i64 %wo
  store i32 %w1, ptr %wd, align 1
  ret void

lt4:
  %ge2 = icmp uge i64 %n, 2
  br i1 %ge2, label %sz3, label %lt2

sz3:
  %h0 = load i16, ptr %src, align 1
  %ho = sub i64 %n, 2
  %hs = getelementptr i8, ptr %src, i64 %ho
  %h1 = load i16, ptr %hs, align 1
  store i16 %h0, ptr %dst, align 1
  %hd = getelementptr i8, ptr %dst, i64 %ho
  store i16 %h1, ptr %hd, align 1
  ret void

lt2:
  %eq1 = icmp eq i64 %n, 1
  br i1 %eq1, label %sz1, label %done

sz1:
  %b0 = load i8, ptr %src, align 1
  store i8 %b0, ptr %dst, align 1
  ret void

done:
  ret void

large:
  %a = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %a, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  tail call void @__npk_str_copy_avx2(ptr %dst, ptr %src, i64 %n)
  ret void

sse2:
  tail call void @__npk_str_copy_sse2(ptr %dst, ptr %src, i64 %n)
  ret void
}

define internal void @__npk_str_zero_avx2(ptr %dst, i64 %n) noinline "target-features"="+avx2,+bmi" "no-builtins" null_pointer_is_valid {
entry:
  %le64 = icmp ule i64 %n, 64
  br i1 %le64, label %sz64, label %large

sz64:
  store <32 x i8> zeroinitializer, ptr %dst, align 1
  %o1 = sub i64 %n, 32
  %d1 = getelementptr i8, ptr %dst, i64 %o1
  store <32 x i8> zeroinitializer, ptr %d1, align 1
  ret void

large:
  store <32 x i8> zeroinitializer, ptr %dst, align 1
  %di = ptrtoint ptr %dst to i64
  %mis = and i64 %di, 31
  %adv = sub i64 32, %mis
  %d0 = getelementptr i8, ptr %dst, i64 %adv
  %rem0 = sub i64 %n, %adv
  %has64 = icmp uge i64 %rem0, 64
  br i1 %has64, label %loop64, label %tail

loop64:
  %dp = phi ptr [ %d0, %large ], [ %dn, %loop64 ]
  %rem = phi i64 [ %rem0, %large ], [ %remn, %loop64 ]
  store <32 x i8> zeroinitializer, ptr %dp, align 32
  %dp1 = getelementptr i8, ptr %dp, i64 32
  store <32 x i8> zeroinitializer, ptr %dp1, align 32
  %dn = getelementptr i8, ptr %dp, i64 64
  %remn = sub i64 %rem, 64
  %more = icmp uge i64 %remn, 64
  br i1 %more, label %loop64, label %tail

tail:
  %t0o = sub i64 %n, 64
  %t1o = sub i64 %n, 32
  %td0 = getelementptr i8, ptr %dst, i64 %t0o
  %td1 = getelementptr i8, ptr %dst, i64 %t1o
  store <32 x i8> zeroinitializer, ptr %td0, align 1
  store <32 x i8> zeroinitializer, ptr %td1, align 1
  ret void
}

define internal void @__npk_str_zero(ptr %dst, i64 %n, i32 %caps) "no-builtins" null_pointer_is_valid {
entry:
  %gt32 = icmp ugt i64 %n, 32
  br i1 %gt32, label %large, label %le32

le32:
  %gt16 = icmp ugt i64 %n, 16
  br i1 %gt16, label %sz32, label %le16

sz32:
  store <16 x i8> zeroinitializer, ptr %dst, align 1
  %o1 = sub i64 %n, 16
  %d1 = getelementptr i8, ptr %dst, i64 %o1
  store <16 x i8> zeroinitializer, ptr %d1, align 1
  ret void

le16:
  %ge8 = icmp uge i64 %n, 8
  br i1 %ge8, label %sz16, label %lt8

sz16:
  store i64 0, ptr %dst, align 1
  %qo = sub i64 %n, 8
  %qd = getelementptr i8, ptr %dst, i64 %qo
  store i64 0, ptr %qd, align 1
  ret void

lt8:
  %ge4 = icmp uge i64 %n, 4
  br i1 %ge4, label %sz7, label %lt4

sz7:
  store i32 0, ptr %dst, align 1
  %wo = sub i64 %n, 4
  %wd = getelementptr i8, ptr %dst, i64 %wo
  store i32 0, ptr %wd, align 1
  ret void

lt4:
  %ge2 = icmp uge i64 %n, 2
  br i1 %ge2, label %sz3, label %lt2

sz3:
  store i16 0, ptr %dst, align 1
  %ho = sub i64 %n, 2
  %hd = getelementptr i8, ptr %dst, i64 %ho
  store i16 0, ptr %hd, align 1
  ret void

lt2:
  %eq1 = icmp eq i64 %n, 1
  br i1 %eq1, label %sz1, label %done

sz1:
  store i8 0, ptr %dst, align 1
  ret void

done:
  ret void

large:
  %a = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %a, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  tail call void @__npk_str_zero_avx2(ptr %dst, i64 %n)
  ret void

sse2:
  store <16 x i8> zeroinitializer, ptr %dst, align 1
  %di = ptrtoint ptr %dst to i64
  %mis = and i64 %di, 15
  %adv = sub i64 16, %mis
  %d0 = getelementptr i8, ptr %dst, i64 %adv
  %rem0 = sub i64 %n, %adv
  %has32 = icmp uge i64 %rem0, 32
  br i1 %has32, label %sloop, label %stail

sloop:
  %dp = phi ptr [ %d0, %sse2 ], [ %dn, %sloop ]
  %rem = phi i64 [ %rem0, %sse2 ], [ %remn, %sloop ]
  store <16 x i8> zeroinitializer, ptr %dp, align 16
  %dp1 = getelementptr i8, ptr %dp, i64 16
  store <16 x i8> zeroinitializer, ptr %dp1, align 16
  %dn = getelementptr i8, ptr %dp, i64 32
  %remn = sub i64 %rem, 32
  %more = icmp uge i64 %remn, 32
  br i1 %more, label %sloop, label %stail

stail:
  %to0 = sub i64 %n, 32
  %to1 = sub i64 %n, 16
  %td0 = getelementptr i8, ptr %dst, i64 %to0
  %td1 = getelementptr i8, ptr %dst, i64 %to1
  store <16 x i8> zeroinitializer, ptr %td0, align 1
  store <16 x i8> zeroinitializer, ptr %td1, align 1
  ret void
}

; ---------- strlen ----------

define internal i64 @__npk_strlen_sse2(ptr %s) noinline "no-builtins" null_pointer_is_valid {
entry:
  %addr = ptrtoint ptr %s to i64
  %mis64 = and i64 %addr, 15
  %aligned_i = and i64 %addr, -16
  %aligned = inttoptr i64 %aligned_i to ptr
  %v0 = load <16 x i8>, ptr %aligned, align 16
  %eq0 = icmp eq <16 x i8> %v0, zeroinitializer
  %s0 = sext <16 x i1> %eq0 to <16 x i8>
  %m0_raw = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %s0)
  %mis32 = trunc i64 %mis64 to i32
  %m0 = lshr i32 %m0_raw, %mis32
  %h0 = icmp ne i32 %m0, 0
  br i1 %h0, label %hit0, label %align64_entry

hit0:
  %tz0 = call i32 @llvm.cttz.i32(i32 %m0, i1 true)
  %r0 = zext i32 %tz0 to i64
  ret i64 %r0

align64_entry:
  %p1 = getelementptr i8, ptr %aligned, i64 16
  br label %align64

align64:
  %pa = phi ptr [ %p1, %align64_entry ], [ %pa_n, %step16 ]
  %pai = ptrtoint ptr %pa to i64
  %mod64 = and i64 %pai, 63
  %is64 = icmp eq i64 %mod64, 0
  br i1 %is64, label %loop64, label %step16

step16:
  %va = load <16 x i8>, ptr %pa, align 16
  %eqa = icmp eq <16 x i8> %va, zeroinitializer
  %sa = sext <16 x i1> %eqa to <16 x i8>
  %ma = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %sa)
  %ha = icmp ne i32 %ma, 0
  %pa_n = getelementptr i8, ptr %pa, i64 16
  br i1 %ha, label %hit_step, label %align64

hit_step:
  %tza = call i32 @llvm.cttz.i32(i32 %ma, i1 true)
  %tza64 = zext i32 %tza to i64
  %da = sub i64 %pai, %addr
  %ra = add i64 %da, %tza64
  ret i64 %ra

loop64:
  %p64 = phi ptr [ %pa, %align64 ], [ %p64n, %loop64 ]
  %u0 = load <16 x i8>, ptr %p64, align 16
  %q1 = getelementptr i8, ptr %p64, i64 16
  %u1 = load <16 x i8>, ptr %q1, align 16
  %q2 = getelementptr i8, ptr %p64, i64 32
  %u2 = load <16 x i8>, ptr %q2, align 16
  %q3 = getelementptr i8, ptr %p64, i64 48
  %u3 = load <16 x i8>, ptr %q3, align 16
  %min01 = call <16 x i8> @llvm.umin.v16i8(<16 x i8> %u0, <16 x i8> %u1)
  %min23 = call <16 x i8> @llvm.umin.v16i8(<16 x i8> %u2, <16 x i8> %u3)
  %minall = call <16 x i8> @llvm.umin.v16i8(<16 x i8> %min01, <16 x i8> %min23)
  %eqz = icmp eq <16 x i8> %minall, zeroinitializer
  %sz = sext <16 x i1> %eqz to <16 x i8>
  %mz = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %sz)
  %any = icmp ne i32 %mz, 0
  %p64n = getelementptr i8, ptr %p64, i64 64
  br i1 %any, label %find64, label %loop64

find64:
  %base = ptrtoint ptr %p64 to i64
  %diff = sub i64 %base, %addr
  %c0 = icmp eq <16 x i8> %u0, zeroinitializer
  %s0x = sext <16 x i1> %c0 to <16 x i8>
  %f0 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %s0x)
  %hf0 = icmp ne i32 %f0, 0
  br i1 %hf0, label %ret64_0, label %chk_f1

chk_f1:
  %c1 = icmp eq <16 x i8> %u1, zeroinitializer
  %s1x = sext <16 x i1> %c1 to <16 x i8>
  %f1 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %s1x)
  %hf1 = icmp ne i32 %f1, 0
  br i1 %hf1, label %ret64_1, label %chk_f2

chk_f2:
  %c2 = icmp eq <16 x i8> %u2, zeroinitializer
  %s2x = sext <16 x i1> %c2 to <16 x i8>
  %f2 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %s2x)
  %hf2 = icmp ne i32 %f2, 0
  br i1 %hf2, label %ret64_2, label %ret64_3

ret64_0:
  %t0 = call i32 @llvm.cttz.i32(i32 %f0, i1 true)
  %t0z = zext i32 %t0 to i64
  %res0 = add i64 %diff, %t0z
  ret i64 %res0

ret64_1:
  %t1 = call i32 @llvm.cttz.i32(i32 %f1, i1 true)
  %t1z = zext i32 %t1 to i64
  %d1 = add i64 %diff, 16
  %res1 = add i64 %d1, %t1z
  ret i64 %res1

ret64_2:
  %t2 = call i32 @llvm.cttz.i32(i32 %f2, i1 true)
  %t2z = zext i32 %t2 to i64
  %d2 = add i64 %diff, 32
  %res2 = add i64 %d2, %t2z
  ret i64 %res2

ret64_3:
  %c3 = icmp eq <16 x i8> %u3, zeroinitializer
  %s3x = sext <16 x i1> %c3 to <16 x i8>
  %f3 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %s3x)
  %t3 = call i32 @llvm.cttz.i32(i32 %f3, i1 true)
  %t3z = zext i32 %t3 to i64
  %d3 = add i64 %diff, 48
  %res3 = add i64 %d3, %t3z
  ret i64 %res3
}

define internal i64 @__npk_strlen_avx2(ptr %s) noinline "target-features"="+avx2,+bmi" "no-builtins" null_pointer_is_valid {
entry:
  %addr = ptrtoint ptr %s to i64
  %mis64 = and i64 %addr, 31
  %aligned_i = and i64 %addr, -32
  %aligned = inttoptr i64 %aligned_i to ptr
  %v0 = load <32 x i8>, ptr %aligned, align 32
  %eq0 = icmp eq <32 x i8> %v0, zeroinitializer
  %s0 = sext <32 x i1> %eq0 to <32 x i8>
  %m0_raw = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s0)
  %mis32 = trunc i64 %mis64 to i32
  %m0 = lshr i32 %m0_raw, %mis32
  %h0 = icmp ne i32 %m0, 0
  br i1 %h0, label %hit0, label %align128_entry

hit0:
  %tz0 = call i32 @llvm.cttz.i32(i32 %m0, i1 true)
  %r0 = zext i32 %tz0 to i64
  ret i64 %r0

align128_entry:
  %p1 = getelementptr i8, ptr %aligned, i64 32
  br label %align128

align128:
  %pa = phi ptr [ %p1, %align128_entry ], [ %pa_n, %step32 ]
  %pai = ptrtoint ptr %pa to i64
  %mod128 = and i64 %pai, 127
  %is128 = icmp eq i64 %mod128, 0
  br i1 %is128, label %loop128, label %step32

step32:
  %va = load <32 x i8>, ptr %pa, align 32
  %eqa = icmp eq <32 x i8> %va, zeroinitializer
  %sa = sext <32 x i1> %eqa to <32 x i8>
  %ma = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %sa)
  %ha = icmp ne i32 %ma, 0
  %pa_n = getelementptr i8, ptr %pa, i64 32
  br i1 %ha, label %hit_step, label %align128

hit_step:
  %tza = call i32 @llvm.cttz.i32(i32 %ma, i1 true)
  %tza64 = zext i32 %tza to i64
  %da = sub i64 %pai, %addr
  %ra = add i64 %da, %tza64
  ret i64 %ra

loop128:
  %p128 = phi ptr [ %pa, %align128 ], [ %p128n, %loop128 ]
  %u0 = load <32 x i8>, ptr %p128, align 32
  %q1 = getelementptr i8, ptr %p128, i64 32
  %u1 = load <32 x i8>, ptr %q1, align 32
  %q2 = getelementptr i8, ptr %p128, i64 64
  %u2 = load <32 x i8>, ptr %q2, align 32
  %q3 = getelementptr i8, ptr %p128, i64 96
  %u3 = load <32 x i8>, ptr %q3, align 32
  %min01 = call <32 x i8> @llvm.umin.v32i8(<32 x i8> %u0, <32 x i8> %u1)
  %min23 = call <32 x i8> @llvm.umin.v32i8(<32 x i8> %u2, <32 x i8> %u3)
  %minall = call <32 x i8> @llvm.umin.v32i8(<32 x i8> %min01, <32 x i8> %min23)
  %eqz = icmp eq <32 x i8> %minall, zeroinitializer
  %sz = sext <32 x i1> %eqz to <32 x i8>
  %mz = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %sz)
  %any = icmp ne i32 %mz, 0
  %p128n = getelementptr i8, ptr %p128, i64 128
  br i1 %any, label %find128, label %loop128

find128:
  %base = ptrtoint ptr %p128 to i64
  %diff = sub i64 %base, %addr
  %c0 = icmp eq <32 x i8> %u0, zeroinitializer
  %s0x = sext <32 x i1> %c0 to <32 x i8>
  %f0 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s0x)
  %hf0 = icmp ne i32 %f0, 0
  br i1 %hf0, label %ret128_0, label %chk_f1

chk_f1:
  %c1 = icmp eq <32 x i8> %u1, zeroinitializer
  %s1x = sext <32 x i1> %c1 to <32 x i8>
  %f1 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s1x)
  %hf1 = icmp ne i32 %f1, 0
  br i1 %hf1, label %ret128_1, label %chk_f2

chk_f2:
  %c2 = icmp eq <32 x i8> %u2, zeroinitializer
  %s2x = sext <32 x i1> %c2 to <32 x i8>
  %f2 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s2x)
  %hf2 = icmp ne i32 %f2, 0
  br i1 %hf2, label %ret128_2, label %ret128_3

ret128_0:
  %t0 = call i32 @llvm.cttz.i32(i32 %f0, i1 true)
  %t0z = zext i32 %t0 to i64
  %res0 = add i64 %diff, %t0z
  ret i64 %res0

ret128_1:
  %t1 = call i32 @llvm.cttz.i32(i32 %f1, i1 true)
  %t1z = zext i32 %t1 to i64
  %d1 = add i64 %diff, 32
  %res1 = add i64 %d1, %t1z
  ret i64 %res1

ret128_2:
  %t2 = call i32 @llvm.cttz.i32(i32 %f2, i1 true)
  %t2z = zext i32 %t2 to i64
  %d2 = add i64 %diff, 64
  %res2 = add i64 %d2, %t2z
  ret i64 %res2

ret128_3:
  %c3 = icmp eq <32 x i8> %u3, zeroinitializer
  %s3x = sext <32 x i1> %c3 to <32 x i8>
  %f3 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s3x)
  %t3 = call i32 @llvm.cttz.i32(i32 %f3, i1 true)
  %t3z = zext i32 %t3 to i64
  %d3 = add i64 %diff, 96
  %res3 = add i64 %d3, %t3z
  ret i64 %res3
}

define internal i64 @__npk_strlen_impl(ptr %s) "no-builtins" null_pointer_is_valid {
entry:
  %c0 = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %uninit = icmp eq i32 %c0, 0
  br i1 %uninit, label %probe, label %have

probe:
  %c1 = call i32 @__npk_str_detect_cpu()
  br label %have

have:
  %caps = phi i32 [ %c0, %entry ], [ %c1, %probe ]
  %a = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %a, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  %r1 = tail call i64 @__npk_strlen_avx2(ptr %s)
  ret i64 %r1

sse2:
  %r2 = tail call i64 @__npk_strlen_sse2(ptr %s)
  ret i64 %r2
}

define i64 @strlen(ptr %s) "no-builtins" null_pointer_is_valid {
entry:
  %r = tail call i64 @__npk_strlen_impl(ptr %s)
  ret i64 %r
}

; ---------- strnlen ----------

define internal i64 @__npk_strnlen_sse2(ptr %s, i64 %n) noinline "no-builtins" null_pointer_is_valid {
entry:
  %addr = ptrtoint ptr %s to i64
  %mis64 = and i64 %addr, 15
  %aligned_i = and i64 %addr, -16
  %aligned = inttoptr i64 %aligned_i to ptr
  %v0 = load <16 x i8>, ptr %aligned, align 16
  %eq0 = icmp eq <16 x i8> %v0, zeroinitializer
  %s0 = sext <16 x i1> %eq0 to <16 x i8>
  %m0_raw = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %s0)
  %mis32 = trunc i64 %mis64 to i32
  %m0 = lshr i32 %m0_raw, %mis32
  %h0 = icmp ne i32 %m0, 0
  br i1 %h0, label %hit0, label %after0

hit0:
  %tz0 = call i32 @llvm.cttz.i32(i32 %m0, i1 true)
  %o0 = zext i32 %tz0 to i64
  %in0 = icmp ult i64 %o0, %n
  %r0 = select i1 %in0, i64 %o0, i64 %n
  ret i64 %r0

after0:
  %avail0 = sub i64 16, %mis64
  %done0 = icmp ule i64 %n, %avail0
  br i1 %done0, label %ret_n, label %loop_entry

loop_entry:
  %p1 = getelementptr i8, ptr %aligned, i64 16
  %rem1 = sub i64 %n, %avail0
  br label %loop

loop:
  %p = phi ptr [ %p1, %loop_entry ], [ %pn, %loop_cont ]
  %rem = phi i64 [ %rem1, %loop_entry ], [ %remn, %loop_cont ]
  %v = load <16 x i8>, ptr %p, align 16
  %eq = icmp eq <16 x i8> %v, zeroinitializer
  %sv = sext <16 x i1> %eq to <16 x i8>
  %m = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %sv)
  %h = icmp ne i32 %m, 0
  br i1 %h, label %hit, label %loop_next

loop_next:
  %done = icmp ule i64 %rem, 16
  br i1 %done, label %ret_n, label %loop_cont

loop_cont:
  %pn = getelementptr i8, ptr %p, i64 16
  %remn = sub i64 %rem, 16
  br label %loop

hit:
  %tz = call i32 @llvm.cttz.i32(i32 %m, i1 true)
  %off = zext i32 %tz to i64
  %in = icmp ult i64 %off, %rem
  %pi = ptrtoint ptr %p to i64
  %d = sub i64 %pi, %addr
  %found = add i64 %d, %off
  %res = select i1 %in, i64 %found, i64 %n
  ret i64 %res

ret_n:
  ret i64 %n
}

define internal i64 @__npk_strnlen_avx2(ptr %s, i64 %n) noinline "target-features"="+avx2,+bmi" "no-builtins" null_pointer_is_valid {
entry:
  %addr = ptrtoint ptr %s to i64
  %mis64 = and i64 %addr, 31
  %aligned_i = and i64 %addr, -32
  %aligned = inttoptr i64 %aligned_i to ptr
  %v0 = load <32 x i8>, ptr %aligned, align 32
  %eq0 = icmp eq <32 x i8> %v0, zeroinitializer
  %s0 = sext <32 x i1> %eq0 to <32 x i8>
  %m0_raw = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s0)
  %mis32 = trunc i64 %mis64 to i32
  %m0 = lshr i32 %m0_raw, %mis32
  %h0 = icmp ne i32 %m0, 0
  br i1 %h0, label %hit0, label %after0

hit0:
  %tz0 = call i32 @llvm.cttz.i32(i32 %m0, i1 true)
  %o0 = zext i32 %tz0 to i64
  %in0 = icmp ult i64 %o0, %n
  %r0 = select i1 %in0, i64 %o0, i64 %n
  ret i64 %r0

after0:
  %avail0 = sub i64 32, %mis64
  %done0 = icmp ule i64 %n, %avail0
  br i1 %done0, label %ret_n, label %align128_entry

align128_entry:
  %p1 = getelementptr i8, ptr %aligned, i64 32
  %rem1 = sub i64 %n, %avail0
  br label %align128

align128:
  %pa = phi ptr [ %p1, %align128_entry ], [ %pa_n, %align128_cont ]
  %ra = phi i64 [ %rem1, %align128_entry ], [ %ra_n, %align128_cont ]
  %pai = ptrtoint ptr %pa to i64
  %mod128 = and i64 %pai, 127
  %is128 = icmp eq i64 %mod128, 0
  %can128 = icmp uge i64 %ra, 128
  %go128 = and i1 %is128, %can128
  br i1 %go128, label %loop128, label %step32

step32:
  %va = load <32 x i8>, ptr %pa, align 32
  %eqa = icmp eq <32 x i8> %va, zeroinitializer
  %sa = sext <32 x i1> %eqa to <32 x i8>
  %ma = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %sa)
  %ha = icmp ne i32 %ma, 0
  br i1 %ha, label %hit_rem, label %align128_next

align128_next:
  %done_a = icmp ule i64 %ra, 32
  br i1 %done_a, label %ret_n, label %align128_cont

align128_cont:
  %pa_n = getelementptr i8, ptr %pa, i64 32
  %ra_n = sub i64 %ra, 32
  br label %align128

loop128:
  %p128 = phi ptr [ %pa, %align128 ], [ %p128n, %loop128_next ]
  %r128 = phi i64 [ %ra, %align128 ], [ %r128n, %loop128_next ]
  %u0 = load <32 x i8>, ptr %p128, align 32
  %q1 = getelementptr i8, ptr %p128, i64 32
  %u1 = load <32 x i8>, ptr %q1, align 32
  %q2 = getelementptr i8, ptr %p128, i64 64
  %u2 = load <32 x i8>, ptr %q2, align 32
  %q3 = getelementptr i8, ptr %p128, i64 96
  %u3 = load <32 x i8>, ptr %q3, align 32
  %min01 = call <32 x i8> @llvm.umin.v32i8(<32 x i8> %u0, <32 x i8> %u1)
  %min23 = call <32 x i8> @llvm.umin.v32i8(<32 x i8> %u2, <32 x i8> %u3)
  %minall = call <32 x i8> @llvm.umin.v32i8(<32 x i8> %min01, <32 x i8> %min23)
  %eqz = icmp eq <32 x i8> %minall, zeroinitializer
  %sz = sext <32 x i1> %eqz to <32 x i8>
  %mz = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %sz)
  %any = icmp ne i32 %mz, 0
  br i1 %any, label %find128, label %loop128_next

loop128_next:
  %p128n = getelementptr i8, ptr %p128, i64 128
  %r128n = sub i64 %r128, 128
  %more128 = icmp uge i64 %r128n, 128
  br i1 %more128, label %loop128, label %tail_chk

find128:
  %base = ptrtoint ptr %p128 to i64
  %diff = sub i64 %base, %addr
  %c0 = icmp eq <32 x i8> %u0, zeroinitializer
  %s0x = sext <32 x i1> %c0 to <32 x i8>
  %f0 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s0x)
  %hf0 = icmp ne i32 %f0, 0
  br i1 %hf0, label %ret128_0, label %chk_f1

chk_f1:
  %c1 = icmp eq <32 x i8> %u1, zeroinitializer
  %s1x = sext <32 x i1> %c1 to <32 x i8>
  %f1 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s1x)
  %hf1 = icmp ne i32 %f1, 0
  br i1 %hf1, label %ret128_1, label %chk_f2

chk_f2:
  %c2 = icmp eq <32 x i8> %u2, zeroinitializer
  %s2x = sext <32 x i1> %c2 to <32 x i8>
  %f2 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s2x)
  %hf2 = icmp ne i32 %f2, 0
  br i1 %hf2, label %ret128_2, label %ret128_3

ret128_0:
  %t0 = call i32 @llvm.cttz.i32(i32 %f0, i1 true)
  %t0z = zext i32 %t0 to i64
  %res0 = add i64 %diff, %t0z
  ret i64 %res0

ret128_1:
  %t1 = call i32 @llvm.cttz.i32(i32 %f1, i1 true)
  %t1z = zext i32 %t1 to i64
  %d1 = add i64 %diff, 32
  %res1 = add i64 %d1, %t1z
  ret i64 %res1

ret128_2:
  %t2 = call i32 @llvm.cttz.i32(i32 %f2, i1 true)
  %t2z = zext i32 %t2 to i64
  %d2 = add i64 %diff, 64
  %res2 = add i64 %d2, %t2z
  ret i64 %res2

ret128_3:
  %c3 = icmp eq <32 x i8> %u3, zeroinitializer
  %s3x = sext <32 x i1> %c3 to <32 x i8>
  %f3 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s3x)
  %t3 = call i32 @llvm.cttz.i32(i32 %f3, i1 true)
  %t3z = zext i32 %t3 to i64
  %d3 = add i64 %diff, 96
  %res3 = add i64 %d3, %t3z
  ret i64 %res3

tail_chk:
  %has_rem = icmp ne i64 %r128n, 0
  br i1 %has_rem, label %tail32, label %ret_n

tail32:
  %pt = phi ptr [ %p128n, %tail_chk ], [ %pt_n, %tail32_cont ]
  %rt = phi i64 [ %r128n, %tail_chk ], [ %rt_n, %tail32_cont ]
  %vt = load <32 x i8>, ptr %pt, align 32
  %eqt = icmp eq <32 x i8> %vt, zeroinitializer
  %st = sext <32 x i1> %eqt to <32 x i8>
  %mt = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %st)
  %ht = icmp ne i32 %mt, 0
  br i1 %ht, label %hit_rem, label %tail32_next

tail32_next:
  %done_t = icmp ule i64 %rt, 32
  br i1 %done_t, label %ret_n, label %tail32_cont

tail32_cont:
  %pt_n = getelementptr i8, ptr %pt, i64 32
  %rt_n = sub i64 %rt, 32
  br label %tail32

hit_rem:
  %hp = phi ptr [ %pa, %step32 ], [ %pt, %tail32 ]
  %hr = phi i64 [ %ra, %step32 ], [ %rt, %tail32 ]
  %hm = phi i32 [ %ma, %step32 ], [ %mt, %tail32 ]
  %htz = call i32 @llvm.cttz.i32(i32 %hm, i1 true)
  %hoff = zext i32 %htz to i64
  %hin = icmp ult i64 %hoff, %hr
  %hpi = ptrtoint ptr %hp to i64
  %hd = sub i64 %hpi, %addr
  %hfound = add i64 %hd, %hoff
  %hres = select i1 %hin, i64 %hfound, i64 %n
  ret i64 %hres

ret_n:
  ret i64 %n
}

define internal i64 @__npk_strnlen_impl(ptr %s, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %empty = icmp eq i64 %n, 0
  br i1 %empty, label %ret0, label %go

ret0:
  ret i64 0

go:
  %c0 = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %uninit = icmp eq i32 %c0, 0
  br i1 %uninit, label %probe, label %have

probe:
  %c1 = call i32 @__npk_str_detect_cpu()
  br label %have

have:
  %caps = phi i32 [ %c0, %go ], [ %c1, %probe ]
  %a = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %a, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  %r1 = tail call i64 @__npk_strnlen_avx2(ptr %s, i64 %n)
  ret i64 %r1

sse2:
  %r2 = tail call i64 @__npk_strnlen_sse2(ptr %s, i64 %n)
  ret i64 %r2
}

define i64 @strnlen(ptr %s, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %r = tail call i64 @__npk_strnlen_impl(ptr %s, i64 %n)
  ret i64 %r
}

; ---------- strchr / strchrnul ----------

define internal ptr @__npk_strchrnul_sse2(ptr %s, i8 %b) noinline "no-builtins" null_pointer_is_valid {
entry:
  %ins = insertelement <16 x i8> poison, i8 %b, i32 0
  %needle = shufflevector <16 x i8> %ins, <16 x i8> poison, <16 x i32> zeroinitializer
  %addr = ptrtoint ptr %s to i64
  %mis64 = and i64 %addr, 15
  %aligned_i = and i64 %addr, -16
  %aligned = inttoptr i64 %aligned_i to ptr
  %v0 = load <16 x i8>, ptr %aligned, align 16
  %ez0 = icmp eq <16 x i8> %v0, zeroinitializer
  %ec0 = icmp eq <16 x i8> %v0, %needle
  %any0 = or <16 x i1> %ez0, %ec0
  %s0 = sext <16 x i1> %any0 to <16 x i8>
  %m0_raw = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %s0)
  %mis32 = trunc i64 %mis64 to i32
  %m0 = lshr i32 %m0_raw, %mis32
  %h0 = icmp ne i32 %m0, 0
  br i1 %h0, label %hit0, label %loop_entry

hit0:
  %tz0 = call i32 @llvm.cttz.i32(i32 %m0, i1 true)
  %off0 = zext i32 %tz0 to i64
  %r0 = getelementptr i8, ptr %s, i64 %off0
  ret ptr %r0

loop_entry:
  %p1 = getelementptr i8, ptr %aligned, i64 16
  br label %loop

loop:
  %p = phi ptr [ %p1, %loop_entry ], [ %pn, %loop ]
  %v = load <16 x i8>, ptr %p, align 16
  %ez = icmp eq <16 x i8> %v, zeroinitializer
  %ec = icmp eq <16 x i8> %v, %needle
  %any = or <16 x i1> %ez, %ec
  %sv = sext <16 x i1> %any to <16 x i8>
  %m = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %sv)
  %h = icmp ne i32 %m, 0
  %pn = getelementptr i8, ptr %p, i64 16
  br i1 %h, label %hit, label %loop

hit:
  %tz = call i32 @llvm.cttz.i32(i32 %m, i1 true)
  %off = zext i32 %tz to i64
  %res = getelementptr i8, ptr %p, i64 %off
  ret ptr %res
}

define internal ptr @__npk_strchrnul_avx2(ptr %s, i8 %b) noinline "target-features"="+avx2,+bmi" "no-builtins" null_pointer_is_valid {
entry:
  %ins = insertelement <32 x i8> poison, i8 %b, i32 0
  %needle = shufflevector <32 x i8> %ins, <32 x i8> poison, <32 x i32> zeroinitializer
  %addr = ptrtoint ptr %s to i64
  %mis64 = and i64 %addr, 31
  %aligned_i = and i64 %addr, -32
  %aligned = inttoptr i64 %aligned_i to ptr
  %v0 = load <32 x i8>, ptr %aligned, align 32
  %ez0 = icmp eq <32 x i8> %v0, zeroinitializer
  %ec0 = icmp eq <32 x i8> %v0, %needle
  %any0 = or <32 x i1> %ez0, %ec0
  %s0 = sext <32 x i1> %any0 to <32 x i8>
  %m0_raw = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s0)
  %mis32 = trunc i64 %mis64 to i32
  %m0 = lshr i32 %m0_raw, %mis32
  %h0 = icmp ne i32 %m0, 0
  br i1 %h0, label %hit0, label %loop_entry

hit0:
  %tz0 = call i32 @llvm.cttz.i32(i32 %m0, i1 true)
  %off0 = zext i32 %tz0 to i64
  %r0 = getelementptr i8, ptr %s, i64 %off0
  ret ptr %r0

loop_entry:
  %p1 = getelementptr i8, ptr %aligned, i64 32
  br label %loop

loop:
  %p = phi ptr [ %p1, %loop_entry ], [ %pn, %loop ]
  %v = load <32 x i8>, ptr %p, align 32
  %ez = icmp eq <32 x i8> %v, zeroinitializer
  %ec = icmp eq <32 x i8> %v, %needle
  %any = or <32 x i1> %ez, %ec
  %sv = sext <32 x i1> %any to <32 x i8>
  %m = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %sv)
  %h = icmp ne i32 %m, 0
  %pn = getelementptr i8, ptr %p, i64 32
  br i1 %h, label %hit, label %loop

hit:
  %tz = call i32 @llvm.cttz.i32(i32 %m, i1 true)
  %off = zext i32 %tz to i64
  %res = getelementptr i8, ptr %p, i64 %off
  ret ptr %res
}

define internal ptr @__npk_strchrnul_impl(ptr %s, i32 %c) "no-builtins" null_pointer_is_valid {
entry:
  %b = trunc i32 %c to i8
  %c0 = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %uninit = icmp eq i32 %c0, 0
  br i1 %uninit, label %probe, label %have

probe:
  %c1 = call i32 @__npk_str_detect_cpu()
  br label %have

have:
  %caps = phi i32 [ %c0, %entry ], [ %c1, %probe ]
  %a = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %a, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  %r1 = tail call ptr @__npk_strchrnul_avx2(ptr %s, i8 %b)
  ret ptr %r1

sse2:
  %r2 = tail call ptr @__npk_strchrnul_sse2(ptr %s, i8 %b)
  ret ptr %r2
}

define ptr @strchrnul(ptr %s, i32 %c) "no-builtins" null_pointer_is_valid {
entry:
  %r = tail call ptr @__npk_strchrnul_impl(ptr %s, i32 %c)
  ret ptr %r
}

; The BSD names belong to the program in ISO C and POSIX.
@index = weak alias ptr (ptr, i32), ptr @strchr
@rindex = weak alias ptr (ptr, i32), ptr @strrchr
define ptr @strchr(ptr %s, i32 %c) "no-builtins" null_pointer_is_valid {
entry:
  %b = trunc i32 %c to i8
  %p = call ptr @__npk_strchrnul_impl(ptr %s, i32 %c)
  %ch = load i8, ptr %p, align 1
  %eq = icmp eq i8 %ch, %b
  %res = select i1 %eq, ptr %p, ptr null
  ret ptr %res
}

; ---------- strrchr (single-pass aligned) ----------

define internal ptr @__npk_strrchr_sse2(ptr %s, i8 %b) noinline "no-builtins" null_pointer_is_valid {
entry:
  %ins = insertelement <16 x i8> poison, i8 %b, i32 0
  %needle = shufflevector <16 x i8> %ins, <16 x i8> poison, <16 x i32> zeroinitializer
  %addr = ptrtoint ptr %s to i64
  %mis64 = and i64 %addr, 15
  %aligned_i = and i64 %addr, -16
  %aligned = inttoptr i64 %aligned_i to ptr
  %v0 = load <16 x i8>, ptr %aligned, align 16
  %ez0 = icmp eq <16 x i8> %v0, zeroinitializer
  %ec0 = icmp eq <16 x i8> %v0, %needle
  %sz0 = sext <16 x i1> %ez0 to <16 x i8>
  %sc0 = sext <16 x i1> %ec0 to <16 x i8>
  %mz0_raw = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %sz0)
  %mc0_raw = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %sc0)
  %mis32 = trunc i64 %mis64 to i32
  %mz0 = lshr i32 %mz0_raw, %mis32
  %mc0 = lshr i32 %mc0_raw, %mis32
  %hz0 = icmp ne i32 %mz0, 0
  br i1 %hz0, label %finish, label %loop_entry

loop_entry:
  %p1 = getelementptr i8, ptr %aligned, i64 16
  br label %loop

loop:
  %p = phi ptr [ %p1, %loop_entry ], [ %pn, %loop ]
  %best_p = phi ptr [ %s, %loop_entry ], [ %next_bp, %loop ]
  %best_m = phi i32 [ %mc0, %loop_entry ], [ %next_bm, %loop ]
  %v = load <16 x i8>, ptr %p, align 16
  %ez = icmp eq <16 x i8> %v, zeroinitializer
  %ec = icmp eq <16 x i8> %v, %needle
  %sz = sext <16 x i1> %ez to <16 x i8>
  %sc = sext <16 x i1> %ec to <16 x i8>
  %mz = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %sz)
  %mc = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %sc)
  %hz = icmp ne i32 %mz, 0
  %has_c = icmp ne i32 %mc, 0
  %next_bp = select i1 %has_c, ptr %p, ptr %best_p
  %next_bm = select i1 %has_c, i32 %mc, i32 %best_m
  %pn = getelementptr i8, ptr %p, i64 16
  br i1 %hz, label %finish, label %loop

finish:
  %fp = phi ptr [ %s, %entry ], [ %p, %loop ]
  %fmz = phi i32 [ %mz0, %entry ], [ %mz, %loop ]
  %fmc = phi i32 [ %mc0, %entry ], [ %mc, %loop ]
  %prev_p = phi ptr [ null, %entry ], [ %best_p, %loop ]
  %prev_m = phi i32 [ 0, %entry ], [ %best_m, %loop ]
  %zm1 = sub i32 %fmz, 1
  %keep = xor i32 %fmz, %zm1
  %valid = and i32 %fmc, %keep
  %cur_hit = icmp ne i32 %valid, 0
  br i1 %cur_hit, label %ret_cur, label %chk_prev

ret_cur:
  %lz = call i32 @llvm.ctlz.i32(i32 %valid, i1 true)
  %idx32 = sub i32 31, %lz
  %idx = zext i32 %idx32 to i64
  %rc = getelementptr i8, ptr %fp, i64 %idx
  ret ptr %rc

chk_prev:
  %prev_hit = icmp ne i32 %prev_m, 0
  br i1 %prev_hit, label %ret_prev, label %ret_null

ret_prev:
  %plz = call i32 @llvm.ctlz.i32(i32 %prev_m, i1 true)
  %pidx32 = sub i32 31, %plz
  %pidx = zext i32 %pidx32 to i64
  %rp = getelementptr i8, ptr %prev_p, i64 %pidx
  ret ptr %rp

ret_null:
  ret ptr null
}

define internal ptr @__npk_strrchr_avx2(ptr %s, i8 %b) noinline "target-features"="+avx2,+bmi" "no-builtins" null_pointer_is_valid {
entry:
  %ins = insertelement <32 x i8> poison, i8 %b, i32 0
  %needle = shufflevector <32 x i8> %ins, <32 x i8> poison, <32 x i32> zeroinitializer
  %addr = ptrtoint ptr %s to i64
  %mis64 = and i64 %addr, 31
  %aligned_i = and i64 %addr, -32
  %aligned = inttoptr i64 %aligned_i to ptr
  %v0 = load <32 x i8>, ptr %aligned, align 32
  %ez0 = icmp eq <32 x i8> %v0, zeroinitializer
  %ec0 = icmp eq <32 x i8> %v0, %needle
  %sz0 = sext <32 x i1> %ez0 to <32 x i8>
  %sc0 = sext <32 x i1> %ec0 to <32 x i8>
  %mz0_raw = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %sz0)
  %mc0_raw = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %sc0)
  %mis32 = trunc i64 %mis64 to i32
  %mz0 = lshr i32 %mz0_raw, %mis32
  %mc0 = lshr i32 %mc0_raw, %mis32
  %hz0 = icmp ne i32 %mz0, 0
  br i1 %hz0, label %finish, label %loop_entry

loop_entry:
  %p1 = getelementptr i8, ptr %aligned, i64 32
  br label %loop

loop:
  %p = phi ptr [ %p1, %loop_entry ], [ %pn, %loop ]
  %best_p = phi ptr [ %s, %loop_entry ], [ %next_bp, %loop ]
  %best_m = phi i32 [ %mc0, %loop_entry ], [ %next_bm, %loop ]
  %v = load <32 x i8>, ptr %p, align 32
  %ez = icmp eq <32 x i8> %v, zeroinitializer
  %ec = icmp eq <32 x i8> %v, %needle
  %sz = sext <32 x i1> %ez to <32 x i8>
  %sc = sext <32 x i1> %ec to <32 x i8>
  %mz = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %sz)
  %mc = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %sc)
  %hz = icmp ne i32 %mz, 0
  %has_c = icmp ne i32 %mc, 0
  %next_bp = select i1 %has_c, ptr %p, ptr %best_p
  %next_bm = select i1 %has_c, i32 %mc, i32 %best_m
  %pn = getelementptr i8, ptr %p, i64 32
  br i1 %hz, label %finish, label %loop

finish:
  %fp = phi ptr [ %s, %entry ], [ %p, %loop ]
  %fmz = phi i32 [ %mz0, %entry ], [ %mz, %loop ]
  %fmc = phi i32 [ %mc0, %entry ], [ %mc, %loop ]
  %prev_p = phi ptr [ null, %entry ], [ %best_p, %loop ]
  %prev_m = phi i32 [ 0, %entry ], [ %best_m, %loop ]
  %zm1 = sub i32 %fmz, 1
  %keep = xor i32 %fmz, %zm1
  %valid = and i32 %fmc, %keep
  %cur_hit = icmp ne i32 %valid, 0
  br i1 %cur_hit, label %ret_cur, label %chk_prev

ret_cur:
  %lz = call i32 @llvm.ctlz.i32(i32 %valid, i1 true)
  %idx32 = sub i32 31, %lz
  %idx = zext i32 %idx32 to i64
  %rc = getelementptr i8, ptr %fp, i64 %idx
  ret ptr %rc

chk_prev:
  %prev_hit = icmp ne i32 %prev_m, 0
  br i1 %prev_hit, label %ret_prev, label %ret_null

ret_prev:
  %plz = call i32 @llvm.ctlz.i32(i32 %prev_m, i1 true)
  %pidx32 = sub i32 31, %plz
  %pidx = zext i32 %pidx32 to i64
  %rp = getelementptr i8, ptr %prev_p, i64 %pidx
  ret ptr %rp

ret_null:
  ret ptr null
}

define ptr @strrchr(ptr %s, i32 %c) "no-builtins" null_pointer_is_valid {
entry:
  %b = trunc i32 %c to i8
  %is0 = icmp eq i8 %b, 0
  br i1 %is0, label %find_end, label %go

find_end:
  %len = call i64 @__npk_strlen_impl(ptr %s)
  %end = getelementptr i8, ptr %s, i64 %len
  ret ptr %end

go:
  %c0 = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %uninit = icmp eq i32 %c0, 0
  br i1 %uninit, label %probe, label %have

probe:
  %c1 = call i32 @__npk_str_detect_cpu()
  br label %have

have:
  %caps = phi i32 [ %c0, %go ], [ %c1, %probe ]
  %a = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %a, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  %r1 = tail call ptr @__npk_strrchr_avx2(ptr %s, i8 %b)
  ret ptr %r1

sse2:
  %r2 = tail call ptr @__npk_strrchr_sse2(ptr %s, i8 %b)
  ret ptr %r2
}

; ---------- strcmp / strncmp (strictly page-guard safe on BOTH pointers) ----------

define internal i32 @__npk_strncmp_sse2(ptr %a, ptr %b, i64 %n) noinline "no-builtins" null_pointer_is_valid {
entry:
  br label %loop

loop:
  %pa = phi ptr [ %a, %entry ], [ %pa64, %vec64_next ], [ %pa16, %vec_next ], [ %pa1, %byte_next ]
  %pb = phi ptr [ %b, %entry ], [ %pb64, %vec64_next ], [ %pb16, %vec_next ], [ %pb1, %byte_next ]
  %rem = phi i64 [ %n, %entry ], [ %rem64, %vec64_next ], [ %rem16, %vec_next ], [ %rem1, %byte_next ]
  br label %chk_page

chk_page:
  %ia = ptrtoint ptr %pa to i64
  %ib = ptrtoint ptr %pb to i64
  %oa = and i64 %ia, 4095
  %ob = and i64 %ib, 4095
  %om = call i64 @llvm.umax.i64(i64 %oa, i64 %ob)
  %ge64 = icmp uge i64 %rem, 64
  %safe64 = icmp ule i64 %om, 4032
  %do64 = and i1 %ge64, %safe64
  br i1 %do64, label %vec64_step, label %chk16

vec64_step:
  %a0 = load <16 x i8>, ptr %pa, align 1
  %b0 = load <16 x i8>, ptr %pb, align 1
  %pa_1 = getelementptr i8, ptr %pa, i64 16
  %pb_1 = getelementptr i8, ptr %pb, i64 16
  %a1 = load <16 x i8>, ptr %pa_1, align 1
  %b1 = load <16 x i8>, ptr %pb_1, align 1
  %pa_2 = getelementptr i8, ptr %pa, i64 32
  %pb_2 = getelementptr i8, ptr %pb, i64 32
  %a2 = load <16 x i8>, ptr %pa_2, align 1
  %b2 = load <16 x i8>, ptr %pb_2, align 1
  %pa_3 = getelementptr i8, ptr %pa, i64 48
  %pb_3 = getelementptr i8, ptr %pb, i64 48
  %a3 = load <16 x i8>, ptr %pa_3, align 1
  %b3 = load <16 x i8>, ptr %pb_3, align 1
  %x0 = xor <16 x i8> %a0, %b0
  %x1 = xor <16 x i8> %a1, %b1
  %x2 = xor <16 x i8> %a2, %b2
  %x3 = xor <16 x i8> %a3, %b3
  %xo01 = or <16 x i8> %x0, %x1
  %xo23 = or <16 x i8> %x2, %x3
  %xall = or <16 x i8> %xo01, %xo23
  %m01 = call <16 x i8> @llvm.umin.v16i8(<16 x i8> %a0, <16 x i8> %a1)
  %m23 = call <16 x i8> @llvm.umin.v16i8(<16 x i8> %a2, <16 x i8> %a3)
  %mall = call <16 x i8> @llvm.umin.v16i8(<16 x i8> %m01, <16 x i8> %m23)
  %eqx = icmp eq <16 x i8> %xall, zeroinitializer
  %nzm = icmp ne <16 x i8> %mall, zeroinitializer
  %ok64 = and <16 x i1> %eqx, %nzm
  %s64 = sext <16 x i1> %ok64 to <16 x i8>
  %m64 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %s64)
  %all64 = icmp eq i32 %m64, 65535
  br i1 %all64, label %vec64_next, label %vec_step

vec64_next:
  %pa64 = getelementptr i8, ptr %pa, i64 64
  %pb64 = getelementptr i8, ptr %pb, i64 64
  %rem64 = sub i64 %rem, 64
  %done64 = icmp eq i64 %rem64, 0
  br i1 %done64, label %equal, label %loop

chk16:
  %safe = icmp ule i64 %om, 4080
  br i1 %safe, label %vec_step, label %byte_step

vec_step:
  %va = load <16 x i8>, ptr %pa, align 1
  %vb = load <16 x i8>, ptr %pb, align 1
  %eq = icmp eq <16 x i8> %va, %vb
  %nz = icmp ne <16 x i8> %va, zeroinitializer
  %ok = and <16 x i1> %eq, %nz
  %sv = sext <16 x i1> %ok to <16 x i8>
  %m = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %sv)
  %all = icmp eq i32 %m, 65535
  br i1 %all, label %vec_next, label %vec_stop

vec_next:
  %pa16 = getelementptr i8, ptr %pa, i64 16
  %pb16 = getelementptr i8, ptr %pb, i64 16
  %rem16 = sub i64 %rem, 16
  %done16 = icmp ule i64 %rem, 16
  br i1 %done16, label %equal, label %loop

; The block never crosses a page. Bytes past the limit do not count.
vec_stop:
  %bad = xor i32 %m, 65535
  %tz = call i32 @llvm.cttz.i32(i32 %bad, i1 true)
  %idx = zext i32 %tz to i64
  %past = icmp uge i64 %idx, %rem
  br i1 %past, label %equal, label %vec_diff

vec_diff:
  %qa = getelementptr i8, ptr %pa, i64 %idx
  %qb = getelementptr i8, ptr %pb, i64 %idx
  %ca = load i8, ptr %qa, align 1
  %cb = load i8, ptr %qb, align 1
  %xa = zext i8 %ca to i32
  %xb = zext i8 %cb to i32
  %diff = sub i32 %xa, %xb
  ret i32 %diff

byte_step:
  %ba = load i8, ptr %pa, align 1
  %bb = load i8, ptr %pb, align 1
  %beq = icmp eq i8 %ba, %bb
  %bnz = icmp ne i8 %ba, 0
  %bcont = and i1 %beq, %bnz
  br i1 %bcont, label %byte_next, label %byte_stop

byte_next:
  %rem1 = sub i64 %rem, 1
  %done1 = icmp eq i64 %rem1, 0
  %pa1 = getelementptr i8, ptr %pa, i64 1
  %pb1 = getelementptr i8, ptr %pb, i64 1
  br i1 %done1, label %equal, label %loop

byte_stop:
  %ya = zext i8 %ba to i32
  %yb = zext i8 %bb to i32
  %bdiff = sub i32 %ya, %yb
  ret i32 %bdiff

equal:
  ret i32 0
}

define internal i32 @__npk_strncmp_avx2(ptr %a, ptr %b, i64 %n) noinline "target-features"="+avx2,+bmi" "no-builtins" null_pointer_is_valid {
entry:
  br label %loop

loop:
  %pa = phi ptr [ %a, %entry ], [ %pa128, %vec128_next ], [ %pa32, %vec_next ], [ %pa1, %byte_next ]
  %pb = phi ptr [ %b, %entry ], [ %pb128, %vec128_next ], [ %pb32, %vec_next ], [ %pb1, %byte_next ]
  %rem = phi i64 [ %n, %entry ], [ %rem128, %vec128_next ], [ %rem32, %vec_next ], [ %rem1, %byte_next ]
  br label %chk_page

chk_page:
  %ia = ptrtoint ptr %pa to i64
  %ib = ptrtoint ptr %pb to i64
  %oa = and i64 %ia, 4095
  %ob = and i64 %ib, 4095
  %om = call i64 @llvm.umax.i64(i64 %oa, i64 %ob)
  %ge128 = icmp uge i64 %rem, 128
  %safe128 = icmp ule i64 %om, 3968
  %do128 = and i1 %ge128, %safe128
  br i1 %do128, label %vec128_step, label %chk32

vec128_step:
  %a0 = load <32 x i8>, ptr %pa, align 1
  %b0 = load <32 x i8>, ptr %pb, align 1
  %pa_1 = getelementptr i8, ptr %pa, i64 32
  %pb_1 = getelementptr i8, ptr %pb, i64 32
  %a1 = load <32 x i8>, ptr %pa_1, align 1
  %b1 = load <32 x i8>, ptr %pb_1, align 1
  %pa_2 = getelementptr i8, ptr %pa, i64 64
  %pb_2 = getelementptr i8, ptr %pb, i64 64
  %a2 = load <32 x i8>, ptr %pa_2, align 1
  %b2 = load <32 x i8>, ptr %pb_2, align 1
  %pa_3 = getelementptr i8, ptr %pa, i64 96
  %pb_3 = getelementptr i8, ptr %pb, i64 96
  %a3 = load <32 x i8>, ptr %pa_3, align 1
  %b3 = load <32 x i8>, ptr %pb_3, align 1
  %x0 = xor <32 x i8> %a0, %b0
  %x1 = xor <32 x i8> %a1, %b1
  %x2 = xor <32 x i8> %a2, %b2
  %x3 = xor <32 x i8> %a3, %b3
  %xo01 = or <32 x i8> %x0, %x1
  %xo23 = or <32 x i8> %x2, %x3
  %xall = or <32 x i8> %xo01, %xo23
  %m01 = call <32 x i8> @llvm.umin.v32i8(<32 x i8> %a0, <32 x i8> %a1)
  %m23 = call <32 x i8> @llvm.umin.v32i8(<32 x i8> %a2, <32 x i8> %a3)
  %mall = call <32 x i8> @llvm.umin.v32i8(<32 x i8> %m01, <32 x i8> %m23)
  %eqx = icmp eq <32 x i8> %xall, zeroinitializer
  %nzm = icmp ne <32 x i8> %mall, zeroinitializer
  %ok128 = and <32 x i1> %eqx, %nzm
  %s128 = sext <32 x i1> %ok128 to <32 x i8>
  %m128 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s128)
  %all128 = icmp eq i32 %m128, -1
  br i1 %all128, label %vec128_next, label %vec_step

vec128_next:
  %pa128 = getelementptr i8, ptr %pa, i64 128
  %pb128 = getelementptr i8, ptr %pb, i64 128
  %rem128 = sub i64 %rem, 128
  %done128 = icmp eq i64 %rem128, 0
  br i1 %done128, label %equal, label %loop

chk32:
  %safe = icmp ule i64 %om, 4064
  br i1 %safe, label %vec_step, label %byte_step

vec_step:
  %va = load <32 x i8>, ptr %pa, align 1
  %vb = load <32 x i8>, ptr %pb, align 1
  %eq = icmp eq <32 x i8> %va, %vb
  %nz = icmp ne <32 x i8> %va, zeroinitializer
  %ok = and <32 x i1> %eq, %nz
  %sv = sext <32 x i1> %ok to <32 x i8>
  %m = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %sv)
  %all = icmp eq i32 %m, -1
  br i1 %all, label %vec_next, label %vec_stop

vec_next:
  %pa32 = getelementptr i8, ptr %pa, i64 32
  %pb32 = getelementptr i8, ptr %pb, i64 32
  %rem32 = sub i64 %rem, 32
  %done32 = icmp ule i64 %rem, 32
  br i1 %done32, label %equal, label %loop

; The block never crosses a page. Bytes past the limit do not count.
vec_stop:
  %bad = xor i32 %m, -1
  %tz = call i32 @llvm.cttz.i32(i32 %bad, i1 true)
  %idx = zext i32 %tz to i64
  %past = icmp uge i64 %idx, %rem
  br i1 %past, label %equal, label %vec_diff

vec_diff:
  %qa = getelementptr i8, ptr %pa, i64 %idx
  %qb = getelementptr i8, ptr %pb, i64 %idx
  %ca = load i8, ptr %qa, align 1
  %cb = load i8, ptr %qb, align 1
  %xa = zext i8 %ca to i32
  %xb = zext i8 %cb to i32
  %diff = sub i32 %xa, %xb
  ret i32 %diff

byte_step:
  %ba = load i8, ptr %pa, align 1
  %bb = load i8, ptr %pb, align 1
  %beq = icmp eq i8 %ba, %bb
  %bnz = icmp ne i8 %ba, 0
  %bcont = and i1 %beq, %bnz
  br i1 %bcont, label %byte_next, label %byte_stop

byte_next:
  %rem1 = sub i64 %rem, 1
  %done1 = icmp eq i64 %rem1, 0
  %pa1 = getelementptr i8, ptr %pa, i64 1
  %pb1 = getelementptr i8, ptr %pb, i64 1
  br i1 %done1, label %equal, label %loop

byte_stop:
  %ya = zext i8 %ba to i32
  %yb = zext i8 %bb to i32
  %bdiff = sub i32 %ya, %yb
  ret i32 %bdiff

equal:
  ret i32 0
}

define i32 @strncmp(ptr %a, ptr %b, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %empty = icmp eq i64 %n, 0
  br i1 %empty, label %ret0, label %chk_eq

chk_eq:
  %same = icmp eq ptr %a, %b
  br i1 %same, label %ret0, label %go

ret0:
  ret i32 0

go:
  %c0 = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %uninit = icmp eq i32 %c0, 0
  br i1 %uninit, label %probe, label %have

probe:
  %c1 = call i32 @__npk_str_detect_cpu()
  br label %have

have:
  %caps = phi i32 [ %c0, %go ], [ %c1, %probe ]
  %f = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %f, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  %r1 = tail call i32 @__npk_strncmp_avx2(ptr %a, ptr %b, i64 %n)
  ret i32 %r1

sse2:
  %r2 = tail call i32 @__npk_strncmp_sse2(ptr %a, ptr %b, i64 %n)
  ret i32 %r2
}

define internal i32 @__npk_strcmp_impl(ptr %a, ptr %b) "no-builtins" null_pointer_is_valid {
entry:
  %same = icmp eq ptr %a, %b
  br i1 %same, label %ret0, label %go

ret0:
  ret i32 0

go:
  %c0 = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %uninit = icmp eq i32 %c0, 0
  br i1 %uninit, label %probe, label %have

probe:
  %c1 = call i32 @__npk_str_detect_cpu()
  br label %have

have:
  %caps = phi i32 [ %c0, %go ], [ %c1, %probe ]
  %f = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %f, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  %r1 = tail call i32 @__npk_strncmp_avx2(ptr %a, ptr %b, i64 -1)
  ret i32 %r1

sse2:
  %r2 = tail call i32 @__npk_strncmp_sse2(ptr %a, ptr %b, i64 -1)
  ret i32 %r2
}

define i32 @strcmp(ptr %a, ptr %b) "no-builtins" null_pointer_is_valid {
entry:
  %r = tail call i32 @__npk_strcmp_impl(ptr %a, ptr %b)
  ret i32 %r
}

; ---------- strcpy / stpcpy / strncpy / stpncpy ----------

define ptr @stpcpy(ptr %dst, ptr %src) "no-builtins" null_pointer_is_valid {
entry:
  %len = call i64 @__npk_strlen_impl(ptr %src)
  %total = add i64 %len, 1
  %caps = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  call void @__npk_str_copy(ptr %dst, ptr %src, i64 %total, i32 %caps)
  %end = getelementptr i8, ptr %dst, i64 %len
  ret ptr %end
}

define ptr @strcpy(ptr %dst, ptr %src) "no-builtins" null_pointer_is_valid {
entry:
  %len = call i64 @__npk_strlen_impl(ptr %src)
  %total = add i64 %len, 1
  %caps = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  call void @__npk_str_copy(ptr %dst, ptr %src, i64 %total, i32 %caps)
  ret ptr %dst
}

define internal ptr @__npk_stpncpy_impl(ptr %dst, ptr %src, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %empty = icmp eq i64 %n, 0
  br i1 %empty, label %ret_dst, label %work

ret_dst:
  ret ptr %dst

work:
  %len = call i64 @__npk_strnlen_impl(ptr %src, i64 %n)
  %caps = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %has_copy = icmp ne i64 %len, 0
  br i1 %has_copy, label %do_copy, label %chk_zero

do_copy:
  call void @__npk_str_copy(ptr %dst, ptr %src, i64 %len, i32 %caps)
  br label %chk_zero

chk_zero:
  %end = getelementptr i8, ptr %dst, i64 %len
  %need_zero = icmp ult i64 %len, %n
  br i1 %need_zero, label %do_zero, label %done

do_zero:
  %zlen = sub i64 %n, %len
  call void @__npk_str_zero(ptr %end, i64 %zlen, i32 %caps)
  br label %done

done:
  ret ptr %end
}

define ptr @stpncpy(ptr %dst, ptr %src, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %r = tail call ptr @__npk_stpncpy_impl(ptr %dst, ptr %src, i64 %n)
  ret ptr %r
}

define ptr @strncpy(ptr %dst, ptr %src, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %ign = call ptr @__npk_stpncpy_impl(ptr %dst, ptr %src, i64 %n)
  ret ptr %dst
}

; ---------- strcoll / strcoll_l / strxfrm / strxfrm_l ----------
; C, C.UTF-8 and en_US.UTF-8 all use unsigned bytewise UTF-8 ordering.

define i32 @strcoll(ptr %a, ptr %b) "no-builtins" null_pointer_is_valid {
entry:
  %r = tail call i32 @__npk_strcmp_impl(ptr %a, ptr %b)
  ret i32 %r
}

define i32 @strcoll_l(ptr %a, ptr %b, ptr %loc) "no-builtins" null_pointer_is_valid {
entry:
  %r = tail call i32 @__npk_strcmp_impl(ptr %a, ptr %b)
  ret i32 %r
}

define internal i64 @__npk_strxfrm_impl(ptr %dst, ptr %src, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %len = call i64 @__npk_strlen_impl(ptr %src)
  %has_room = icmp ne i64 %n, 0
  br i1 %has_room, label %do_copy, label %done

do_copy:
  %fits = icmp ugt i64 %n, %len
  %len1 = add i64 %len, 1
  %size = select i1 %fits, i64 %len1, i64 %n
  %caps = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  call void @__npk_str_copy(ptr %dst, ptr %src, i64 %size, i32 %caps)
  br label %done

done:
  ret i64 %len
}

define i64 @strxfrm(ptr %dst, ptr %src, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %r = tail call i64 @__npk_strxfrm_impl(ptr %dst, ptr %src, i64 %n)
  ret i64 %r
}

define i64 @strxfrm_l(ptr %dst, ptr %src, i64 %n, ptr %loc) "no-builtins" null_pointer_is_valid {
entry:
  %r = tail call i64 @__npk_strxfrm_impl(ptr %dst, ptr %src, i64 %n)
  ret i64 %r
}

; ---------- wcslen / wcsnlen / wmemchr ----------
; Index of the first c among n elements, or n. Aligned loads stay inside the
; page of an element that may be read. A hit past the limit does not count.

define internal i64 @__npk_wide_scan(ptr %s, i32 %c, i64 %n) noinline "no-builtins" null_pointer_is_valid {
entry:
  %addr = ptrtoint ptr %s to i64
  %odd = and i64 %addr, 3
  %is_odd = icmp ne i64 %odd, 0
  br i1 %is_odd, label %slow, label %head

slow:
  %si = phi i64 [ 0, %entry ], [ %si_n, %slow_more ]
  %s_end = icmp uge i64 %si, %n
  br i1 %s_end, label %none, label %slow_look

slow_look:
  %sp = getelementptr i32, ptr %s, i64 %si
  %sv = load i32, ptr %sp, align 1
  %s_hit = icmp eq i32 %sv, %c
  br i1 %s_hit, label %slow_hit, label %slow_more

slow_more:
  %si_n = add i64 %si, 1
  br label %slow

slow_hit:
  ret i64 %si

none:
  ret i64 %n

head:
  %any = icmp eq i64 %n, 0
  br i1 %any, label %none, label %first

first:
  %ins = insertelement <4 x i32> poison, i32 %c, i32 0
  %cv = shufflevector <4 x i32> %ins, <4 x i32> poison, <4 x i32> zeroinitializer
  %mis = and i64 %addr, 15
  %base_i = and i64 %addr, -16
  %base = inttoptr i64 %base_i to ptr
  %v0 = load <4 x i32>, ptr %base, align 16
  %e0 = icmp eq <4 x i32> %v0, %cv
  %x0 = sext <4 x i1> %e0 to <4 x i32>
  %b0 = bitcast <4 x i32> %x0 to <16 x i8>
  %m0w = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %b0)
  %mis32 = trunc i64 %mis to i32
  %m0 = lshr i32 %m0w, %mis32
  %h0 = icmp ne i32 %m0, 0
  %left = sub i64 16, %mis
  %start = lshr i64 %left, 2
  br i1 %h0, label %found, label %step

step:
  %i = phi i64 [ %start, %first ], [ %i4, %step_next ], [ %j, %wide ]
  %i_end = icmp uge i64 %i, %n
  br i1 %i_end, label %none, label %step_look

step_look:
  %p = getelementptr i32, ptr %s, i64 %i
  %v = load <4 x i32>, ptr %p, align 16
  %e = icmp eq <4 x i32> %v, %cv
  %x = sext <4 x i1> %e to <4 x i32>
  %b = bitcast <4 x i32> %x to <16 x i8>
  %m = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %b)
  %h = icmp ne i32 %m, 0
  br i1 %h, label %found, label %step_next

step_next:
  %i4 = add i64 %i, 4
  %pn = getelementptr i32, ptr %s, i64 %i4
  %pni = ptrtoint ptr %pn to i64
  %mod = and i64 %pni, 63
  %on64 = icmp eq i64 %mod, 0
  br i1 %on64, label %wide, label %step

wide:
  %j = phi i64 [ %i4, %step_next ], [ %j16, %wide_next ]
  %j_end = icmp uge i64 %j, %n
  br i1 %j_end, label %step, label %wide_look

wide_look:
  %q0 = getelementptr i32, ptr %s, i64 %j
  %q1 = getelementptr i8, ptr %q0, i64 16
  %q2 = getelementptr i8, ptr %q0, i64 32
  %q3 = getelementptr i8, ptr %q0, i64 48
  %w0 = load <4 x i32>, ptr %q0, align 16
  %w1 = load <4 x i32>, ptr %q1, align 16
  %w2 = load <4 x i32>, ptr %q2, align 16
  %w3 = load <4 x i32>, ptr %q3, align 16
  %c0 = icmp eq <4 x i32> %w0, %cv
  %c1 = icmp eq <4 x i32> %w1, %cv
  %c2 = icmp eq <4 x i32> %w2, %cv
  %c3 = icmp eq <4 x i32> %w3, %cv
  %o01 = or <4 x i1> %c0, %c1
  %o23 = or <4 x i1> %c2, %c3
  %oall = or <4 x i1> %o01, %o23
  %ox = sext <4 x i1> %oall to <4 x i32>
  %ob = bitcast <4 x i32> %ox to <16 x i8>
  %om = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %ob)
  %oh = icmp ne i32 %om, 0
  br i1 %oh, label %narrow, label %wide_next

wide_next:
  %j16 = add i64 %j, 16
  br label %wide

; One of these four blocks holds the first match.
narrow:
  %k = phi i64 [ %j, %wide_look ], [ %k4, %narrow_next ]
  %kp = getelementptr i32, ptr %s, i64 %k
  %kv = load <4 x i32>, ptr %kp, align 16
  %ke = icmp eq <4 x i32> %kv, %cv
  %kx = sext <4 x i1> %ke to <4 x i32>
  %kb = bitcast <4 x i32> %kx to <16 x i8>
  %km = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %kb)
  %kh = icmp ne i32 %km, 0
  br i1 %kh, label %found, label %narrow_next

narrow_next:
  %k4 = add i64 %k, 4
  br label %narrow

found:
  %at = phi i64 [ 0, %first ], [ %i, %step_look ], [ %k, %narrow ]
  %bits = phi i32 [ %m0, %first ], [ %m, %step_look ], [ %km, %narrow ]
  %tz = call i32 @llvm.cttz.i32(i32 %bits, i1 true)
  %lane = lshr i32 %tz, 2
  %lane64 = zext i32 %lane to i64
  %idx = add i64 %at, %lane64
  %r = call i64 @llvm.umin.i64(i64 %idx, i64 %n)
  ret i64 %r
}

define i64 @wcslen(ptr %s) "no-builtins" null_pointer_is_valid {
  %r = tail call i64 @__npk_wide_scan(ptr %s, i32 0, i64 -1)
  ret i64 %r
}

define i64 @wcsnlen(ptr %s, i64 %n) "no-builtins" null_pointer_is_valid {
  %r = tail call i64 @__npk_wide_scan(ptr %s, i32 0, i64 %n)
  ret i64 %r
}

define ptr @wmemchr(ptr %s, i32 %c, i64 %n) "no-builtins" null_pointer_is_valid {
  %i = call i64 @__npk_wide_scan(ptr %s, i32 %c, i64 %n)
  %hit = icmp ult i64 %i, %n
  %p = getelementptr i32, ptr %s, i64 %i
  %r = select i1 %hit, ptr %p, ptr null
  ret ptr %r
}
