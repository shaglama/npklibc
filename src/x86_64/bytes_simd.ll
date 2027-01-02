; Baseline x86-64 SSE2 and runtime-dispatched AVX2+BMI1 byte routines.
; No baseline function carries +avx/+avx2/+bmi features; AVX2 helpers are
; noinline so LLVM isolates YMM codegen and emits vzeroupper at every exit.

@__npk_cpu_caps = external global i32

declare i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8>)
declare i32 @llvm.x86.avx2.pmovmskb(<32 x i8>)
declare i32 @llvm.cttz.i32(i32, i1 immarg)
declare i32 @llvm.ctlz.i32(i32, i1 immarg)
declare i64 @llvm.cttz.i64(i64, i1 immarg)

; Probe CPUID + XGETBV lazily once and cache in @__npk_cpu_caps:
;   bit 0 (1): probed (baseline SSE2)
;   bit 1 (2): OSXSAVE + XGETBV(YMM) + AVX2 + BMI1
;   bit 2 (4): ERMS
define internal i32 @__npk_bytes_detect_cpu() noinline "no-builtins" null_pointer_is_valid {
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

; ---------- memcpy / mempcpy / memmove ----------

define internal ptr @__npk_memcpy_sse2(ptr %dst, ptr %src, i64 %n) noinline "no-builtins" null_pointer_is_valid {
entry:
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
  %dp = phi ptr [ %d0, %entry ], [ %dn, %loop64 ]
  %sp = phi ptr [ %s0, %entry ], [ %sn, %loop64 ]
  %rem = phi i64 [ %rem0, %entry ], [ %remn, %loop64 ]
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
  ret ptr %dst
}

define internal ptr @__npk_memcpy_avx2(ptr %dst, ptr %src, i64 %n) noinline "target-features"="+avx2,+bmi" "no-builtins" null_pointer_is_valid {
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
  ret ptr %dst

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
  ret ptr %dst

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
  ret ptr %dst
}

define internal ptr @__npk_memmove_sse2(ptr %dst, ptr %src, i64 %n) noinline "no-builtins" null_pointer_is_valid {
entry:
  %same = icmp eq ptr %dst, %src
  br i1 %same, label %done, label %chk64

chk64:
  %le64 = icmp ule i64 %n, 64
  br i1 %le64, label %sz64, label %dir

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
  ret ptr %dst

dir:
  %di = ptrtoint ptr %dst to i64
  %si = ptrtoint ptr %src to i64
  %diff_ds = sub i64 %di, %si
  %diff_sd = sub i64 %si, %di
  %no_ov1 = icmp uge i64 %diff_ds, %n
  %no_ov2 = icmp uge i64 %diff_sd, %n
  %disjoint = and i1 %no_ov1, %no_ov2
  br i1 %disjoint, label %fast_copy, label %overlap

fast_copy:
  %fc = tail call ptr @__npk_memcpy_sse2(ptr %dst, ptr %src, i64 %n)
  ret ptr %fc

overlap:
  %back = icmp ult i64 %diff_ds, %n
  br i1 %back, label %bwd, label %fwd

fwd:
  %tail_off = sub i64 %n, 16
  %ts = getelementptr i8, ptr %src, i64 %tail_off
  %tail0 = load <16 x i8>, ptr %ts, align 1
  br label %fwd64

fwd64:
  %fi = phi i64 [ 0, %fwd ], [ %fi_n, %fwd64 ]
  %fsp0 = getelementptr i8, ptr %src, i64 %fi
  %fsp1 = getelementptr i8, ptr %fsp0, i64 16
  %fsp2 = getelementptr i8, ptr %fsp0, i64 32
  %fsp3 = getelementptr i8, ptr %fsp0, i64 48
  %fl0 = load <16 x i8>, ptr %fsp0, align 1
  %fl1 = load <16 x i8>, ptr %fsp1, align 1
  %fl2 = load <16 x i8>, ptr %fsp2, align 1
  %fl3 = load <16 x i8>, ptr %fsp3, align 1
  %fdp0 = getelementptr i8, ptr %dst, i64 %fi
  %fdp1 = getelementptr i8, ptr %fdp0, i64 16
  %fdp2 = getelementptr i8, ptr %fdp0, i64 32
  %fdp3 = getelementptr i8, ptr %fdp0, i64 48
  store <16 x i8> %fl0, ptr %fdp0, align 1
  store <16 x i8> %fl1, ptr %fdp1, align 1
  store <16 x i8> %fl2, ptr %fdp2, align 1
  store <16 x i8> %fl3, ptr %fdp3, align 1
  %fi_n = add i64 %fi, 64
  %frem = sub i64 %n, %fi_n
  %fmore64 = icmp uge i64 %frem, 64
  br i1 %fmore64, label %fwd64, label %fwd16_chk

fwd16_chk:
  %fhas16 = icmp uge i64 %frem, 16
  br i1 %fhas16, label %fwd16, label %fwd_tail

fwd16:
  %f16i = phi i64 [ %fi_n, %fwd16_chk ], [ %f16n, %fwd16 ]
  %f16s = getelementptr i8, ptr %src, i64 %f16i
  %f16d = getelementptr i8, ptr %dst, i64 %f16i
  %f16v = load <16 x i8>, ptr %f16s, align 1
  store <16 x i8> %f16v, ptr %f16d, align 1
  %f16n = add i64 %f16i, 16
  %f16rem = sub i64 %n, %f16n
  %fmore16 = icmp uge i64 %f16rem, 16
  br i1 %fmore16, label %fwd16, label %fwd_tail

fwd_tail:
  %td = getelementptr i8, ptr %dst, i64 %tail_off
  store <16 x i8> %tail0, ptr %td, align 1
  ret ptr %dst

bwd:
  %head0 = load <16 x i8>, ptr %src, align 1
  br label %bwd64

bwd64:
  %bi = phi i64 [ %n, %bwd ], [ %bi_n, %bwd64 ]
  %bi_n = sub i64 %bi, 64
  %bsp0 = getelementptr i8, ptr %src, i64 %bi_n
  %bsp1 = getelementptr i8, ptr %bsp0, i64 16
  %bsp2 = getelementptr i8, ptr %bsp0, i64 32
  %bsp3 = getelementptr i8, ptr %bsp0, i64 48
  %bl3 = load <16 x i8>, ptr %bsp3, align 1
  %bl2 = load <16 x i8>, ptr %bsp2, align 1
  %bl1 = load <16 x i8>, ptr %bsp1, align 1
  %bl0 = load <16 x i8>, ptr %bsp0, align 1
  %bdp0 = getelementptr i8, ptr %dst, i64 %bi_n
  %bdp1 = getelementptr i8, ptr %bdp0, i64 16
  %bdp2 = getelementptr i8, ptr %bdp0, i64 32
  %bdp3 = getelementptr i8, ptr %bdp0, i64 48
  store <16 x i8> %bl3, ptr %bdp3, align 1
  store <16 x i8> %bl2, ptr %bdp2, align 1
  store <16 x i8> %bl1, ptr %bdp1, align 1
  store <16 x i8> %bl0, ptr %bdp0, align 1
  %bmore64 = icmp uge i64 %bi_n, 64
  br i1 %bmore64, label %bwd64, label %bwd16_chk

bwd16_chk:
  %bhas16 = icmp ugt i64 %bi_n, 16
  br i1 %bhas16, label %bwd16, label %bwd_head

bwd16:
  %b16i = phi i64 [ %bi_n, %bwd16_chk ], [ %b16n, %bwd16 ]
  %b16n = sub i64 %b16i, 16
  %b16s = getelementptr i8, ptr %src, i64 %b16n
  %b16d = getelementptr i8, ptr %dst, i64 %b16n
  %b16v = load <16 x i8>, ptr %b16s, align 1
  store <16 x i8> %b16v, ptr %b16d, align 1
  %bmore16 = icmp ugt i64 %b16n, 16
  br i1 %bmore16, label %bwd16, label %bwd_head

bwd_head:
  store <16 x i8> %head0, ptr %dst, align 1
  ret ptr %dst

done:
  ret ptr %dst
}

define internal ptr @__npk_memmove_avx2(ptr %dst, ptr %src, i64 %n) noinline "target-features"="+avx2,+bmi" "no-builtins" null_pointer_is_valid {
entry:
  %same = icmp eq ptr %dst, %src
  br i1 %same, label %done, label %chk64

chk64:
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
  ret ptr %dst

chk128:
  %le128 = icmp ule i64 %n, 128
  br i1 %le128, label %sz128, label %dir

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
  ret ptr %dst

dir:
  %di = ptrtoint ptr %dst to i64
  %si = ptrtoint ptr %src to i64
  %diff_ds = sub i64 %di, %si
  %diff_sd = sub i64 %si, %di
  %no_ov1 = icmp uge i64 %diff_ds, %n
  %no_ov2 = icmp uge i64 %diff_sd, %n
  %disjoint = and i1 %no_ov1, %no_ov2
  br i1 %disjoint, label %fast_copy, label %overlap

fast_copy:
  %fc = tail call ptr @__npk_memcpy_avx2(ptr %dst, ptr %src, i64 %n)
  ret ptr %fc

overlap:
  %back = icmp ult i64 %diff_ds, %n
  br i1 %back, label %bwd, label %fwd

fwd:
  %tail_off = sub i64 %n, 32
  %ts = getelementptr i8, ptr %src, i64 %tail_off
  %tail0 = load <32 x i8>, ptr %ts, align 1
  br label %fwd128

fwd128:
  %fi = phi i64 [ 0, %fwd ], [ %fi_n, %fwd128 ]
  %fsp0 = getelementptr i8, ptr %src, i64 %fi
  %fsp1 = getelementptr i8, ptr %fsp0, i64 32
  %fsp2 = getelementptr i8, ptr %fsp0, i64 64
  %fsp3 = getelementptr i8, ptr %fsp0, i64 96
  %fl0 = load <32 x i8>, ptr %fsp0, align 1
  %fl1 = load <32 x i8>, ptr %fsp1, align 1
  %fl2 = load <32 x i8>, ptr %fsp2, align 1
  %fl3 = load <32 x i8>, ptr %fsp3, align 1
  %fdp0 = getelementptr i8, ptr %dst, i64 %fi
  %fdp1 = getelementptr i8, ptr %fdp0, i64 32
  %fdp2 = getelementptr i8, ptr %fdp0, i64 64
  %fdp3 = getelementptr i8, ptr %fdp0, i64 96
  store <32 x i8> %fl0, ptr %fdp0, align 1
  store <32 x i8> %fl1, ptr %fdp1, align 1
  store <32 x i8> %fl2, ptr %fdp2, align 1
  store <32 x i8> %fl3, ptr %fdp3, align 1
  %fi_n = add i64 %fi, 128
  %frem = sub i64 %n, %fi_n
  %fmore128 = icmp uge i64 %frem, 128
  br i1 %fmore128, label %fwd128, label %fwd32_chk

fwd32_chk:
  %fhas32 = icmp uge i64 %frem, 32
  br i1 %fhas32, label %fwd32, label %fwd_tail

fwd32:
  %f32i = phi i64 [ %fi_n, %fwd32_chk ], [ %f32n, %fwd32 ]
  %f32s = getelementptr i8, ptr %src, i64 %f32i
  %f32d = getelementptr i8, ptr %dst, i64 %f32i
  %f32v = load <32 x i8>, ptr %f32s, align 1
  store <32 x i8> %f32v, ptr %f32d, align 1
  %f32n = add i64 %f32i, 32
  %f32rem = sub i64 %n, %f32n
  %fmore32 = icmp uge i64 %f32rem, 32
  br i1 %fmore32, label %fwd32, label %fwd_tail

fwd_tail:
  %td = getelementptr i8, ptr %dst, i64 %tail_off
  store <32 x i8> %tail0, ptr %td, align 1
  ret ptr %dst

bwd:
  %head0 = load <32 x i8>, ptr %src, align 1
  br label %bwd128

bwd128:
  %bi = phi i64 [ %n, %bwd ], [ %bi_n, %bwd128 ]
  %bi_n = sub i64 %bi, 128
  %bsp0 = getelementptr i8, ptr %src, i64 %bi_n
  %bsp1 = getelementptr i8, ptr %bsp0, i64 32
  %bsp2 = getelementptr i8, ptr %bsp0, i64 64
  %bsp3 = getelementptr i8, ptr %bsp0, i64 96
  %bl3 = load <32 x i8>, ptr %bsp3, align 1
  %bl2 = load <32 x i8>, ptr %bsp2, align 1
  %bl1 = load <32 x i8>, ptr %bsp1, align 1
  %bl0 = load <32 x i8>, ptr %bsp0, align 1
  %bdp0 = getelementptr i8, ptr %dst, i64 %bi_n
  %bdp1 = getelementptr i8, ptr %bdp0, i64 32
  %bdp2 = getelementptr i8, ptr %bdp0, i64 64
  %bdp3 = getelementptr i8, ptr %bdp0, i64 96
  store <32 x i8> %bl3, ptr %bdp3, align 1
  store <32 x i8> %bl2, ptr %bdp2, align 1
  store <32 x i8> %bl1, ptr %bdp1, align 1
  store <32 x i8> %bl0, ptr %bdp0, align 1
  %bmore128 = icmp uge i64 %bi_n, 128
  br i1 %bmore128, label %bwd128, label %bwd32_chk

bwd32_chk:
  %bhas32 = icmp ugt i64 %bi_n, 32
  br i1 %bhas32, label %bwd32, label %bwd_head

bwd32:
  %b32i = phi i64 [ %bi_n, %bwd32_chk ], [ %b32n, %bwd32 ]
  %b32n = sub i64 %b32i, 32
  %b32s = getelementptr i8, ptr %src, i64 %b32n
  %b32d = getelementptr i8, ptr %dst, i64 %b32n
  %b32v = load <32 x i8>, ptr %b32s, align 1
  store <32 x i8> %b32v, ptr %b32d, align 1
  %bmore32 = icmp ugt i64 %b32n, 32
  br i1 %bmore32, label %bwd32, label %bwd_head

bwd_head:
  store <32 x i8> %head0, ptr %dst, align 1
  ret ptr %dst

done:
  ret ptr %dst
}

define internal void @__npk_copy_small(ptr %dst, ptr %src, i64 %n) alwaysinline "no-builtins" null_pointer_is_valid {
entry:
  %gt32 = icmp ugt i64 %n, 32
  br i1 %gt32, label %sz64, label %le32

sz64:
  %u0 = load <16 x i8>, ptr %src, align 1
  %us1 = getelementptr i8, ptr %src, i64 16
  %u1 = load <16 x i8>, ptr %us1, align 1
  %uo2 = sub i64 %n, 32
  %us2 = getelementptr i8, ptr %src, i64 %uo2
  %u2 = load <16 x i8>, ptr %us2, align 1
  %uo3 = sub i64 %n, 16
  %us3 = getelementptr i8, ptr %src, i64 %uo3
  %u3 = load <16 x i8>, ptr %us3, align 1
  store <16 x i8> %u0, ptr %dst, align 1
  %ud1 = getelementptr i8, ptr %dst, i64 16
  store <16 x i8> %u1, ptr %ud1, align 1
  %ud2 = getelementptr i8, ptr %dst, i64 %uo2
  store <16 x i8> %u2, ptr %ud2, align 1
  %ud3 = getelementptr i8, ptr %dst, i64 %uo3
  store <16 x i8> %u3, ptr %ud3, align 1
  ret void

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
}

define internal ptr @__npk_memcpy_impl(ptr %dst, ptr %src, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %small = icmp ule i64 %n, 64
  br i1 %small, label %do_small, label %large

do_small:
  call void @__npk_copy_small(ptr %dst, ptr %src, i64 %n)
  ret ptr %dst

large:
  %c0 = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %uninit = icmp eq i32 %c0, 0
  br i1 %uninit, label %probe, label %have

probe:
  %c1 = call i32 @__npk_bytes_detect_cpu()
  br label %have

have:
  %caps = phi i32 [ %c0, %large ], [ %c1, %probe ]
  %a = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %a, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  %r1 = tail call ptr @__npk_memcpy_avx2(ptr %dst, ptr %src, i64 %n)
  ret ptr %r1

sse2:
  %r2 = tail call ptr @__npk_memcpy_sse2(ptr %dst, ptr %src, i64 %n)
  ret ptr %r2
}

define ptr @memcpy(ptr %dst, ptr %src, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %r = tail call ptr @__npk_memcpy_impl(ptr %dst, ptr %src, i64 %n)
  ret ptr %r
}

define ptr @mempcpy(ptr %dst, ptr %src, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %r = call ptr @__npk_memcpy_impl(ptr %dst, ptr %src, i64 %n)
  %end = getelementptr i8, ptr %dst, i64 %n
  ret ptr %end
}

define ptr @memmove(ptr %dst, ptr %src, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %small = icmp ule i64 %n, 64
  br i1 %small, label %do_small, label %large

do_small:
  call void @__npk_copy_small(ptr %dst, ptr %src, i64 %n)
  ret ptr %dst

large:
  %c0 = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %uninit = icmp eq i32 %c0, 0
  br i1 %uninit, label %probe, label %have

probe:
  %c1 = call i32 @__npk_bytes_detect_cpu()
  br label %have

have:
  %caps = phi i32 [ %c0, %large ], [ %c1, %probe ]
  %a = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %a, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  %r1 = tail call ptr @__npk_memmove_avx2(ptr %dst, ptr %src, i64 %n)
  ret ptr %r1

sse2:
  %r2 = tail call ptr @__npk_memmove_sse2(ptr %dst, ptr %src, i64 %n)
  ret ptr %r2
}

; ---------- memset / memset_explicit ----------

define internal ptr @__npk_memset_sse2(ptr %dst, i8 %b, i64 %n) noinline "no-builtins" null_pointer_is_valid {
entry:
  %ins = insertelement <16 x i8> poison, i8 %b, i32 0
  %vec = shufflevector <16 x i8> %ins, <16 x i8> poison, <16 x i32> zeroinitializer
  %le64 = icmp ule i64 %n, 64
  br i1 %le64, label %sz64, label %large

sz64:
  store <16 x i8> %vec, ptr %dst, align 1
  %d1 = getelementptr i8, ptr %dst, i64 16
  store <16 x i8> %vec, ptr %d1, align 1
  %o2 = sub i64 %n, 32
  %d2 = getelementptr i8, ptr %dst, i64 %o2
  store <16 x i8> %vec, ptr %d2, align 1
  %o3 = sub i64 %n, 16
  %d3 = getelementptr i8, ptr %dst, i64 %o3
  store <16 x i8> %vec, ptr %d3, align 1
  ret ptr %dst

large:
  store <16 x i8> %vec, ptr %dst, align 1
  %di = ptrtoint ptr %dst to i64
  %mis = and i64 %di, 15
  %adv = sub i64 16, %mis
  %d0 = getelementptr i8, ptr %dst, i64 %adv
  %rem0 = sub i64 %n, %adv
  %has64 = icmp uge i64 %rem0, 64
  br i1 %has64, label %loop64, label %tail

loop64:
  %dp = phi ptr [ %d0, %large ], [ %dn, %loop64 ]
  %rem = phi i64 [ %rem0, %large ], [ %remn, %loop64 ]
  store <16 x i8> %vec, ptr %dp, align 16
  %dp1 = getelementptr i8, ptr %dp, i64 16
  store <16 x i8> %vec, ptr %dp1, align 16
  %dp2 = getelementptr i8, ptr %dp, i64 32
  store <16 x i8> %vec, ptr %dp2, align 16
  %dp3 = getelementptr i8, ptr %dp, i64 48
  store <16 x i8> %vec, ptr %dp3, align 16
  %dn = getelementptr i8, ptr %dp, i64 64
  %remn = sub i64 %rem, 64
  %more = icmp uge i64 %remn, 64
  br i1 %more, label %loop64, label %tail

tail:
  %t0o = sub i64 %n, 64
  %t1o = sub i64 %n, 48
  %t2o = sub i64 %n, 32
  %t3o = sub i64 %n, 16
  %td0 = getelementptr i8, ptr %dst, i64 %t0o
  %td1 = getelementptr i8, ptr %dst, i64 %t1o
  %td2 = getelementptr i8, ptr %dst, i64 %t2o
  %td3 = getelementptr i8, ptr %dst, i64 %t3o
  store <16 x i8> %vec, ptr %td0, align 1
  store <16 x i8> %vec, ptr %td1, align 1
  store <16 x i8> %vec, ptr %td2, align 1
  store <16 x i8> %vec, ptr %td3, align 1
  ret ptr %dst
}

define internal ptr @__npk_memset_avx2(ptr %dst, i8 %b, i64 %n) noinline "target-features"="+avx2,+bmi" "no-builtins" null_pointer_is_valid {
entry:
  %ins = insertelement <32 x i8> poison, i8 %b, i32 0
  %vec = shufflevector <32 x i8> %ins, <32 x i8> poison, <32 x i32> zeroinitializer
  %le64 = icmp ule i64 %n, 64
  br i1 %le64, label %sz64, label %chk128

sz64:
  store <32 x i8> %vec, ptr %dst, align 1
  %o1 = sub i64 %n, 32
  %d1 = getelementptr i8, ptr %dst, i64 %o1
  store <32 x i8> %vec, ptr %d1, align 1
  ret ptr %dst

chk128:
  %le128 = icmp ule i64 %n, 128
  br i1 %le128, label %sz128, label %large

sz128:
  store <32 x i8> %vec, ptr %dst, align 1
  %wd1 = getelementptr i8, ptr %dst, i64 32
  store <32 x i8> %vec, ptr %wd1, align 1
  %wo2 = sub i64 %n, 64
  %wd2 = getelementptr i8, ptr %dst, i64 %wo2
  store <32 x i8> %vec, ptr %wd2, align 1
  %wo3 = sub i64 %n, 32
  %wd3 = getelementptr i8, ptr %dst, i64 %wo3
  store <32 x i8> %vec, ptr %wd3, align 1
  ret ptr %dst

large:
  store <32 x i8> %vec, ptr %dst, align 1
  %di = ptrtoint ptr %dst to i64
  %mis = and i64 %di, 31
  %adv = sub i64 32, %mis
  %d0 = getelementptr i8, ptr %dst, i64 %adv
  %rem0 = sub i64 %n, %adv
  %has128 = icmp uge i64 %rem0, 128
  br i1 %has128, label %loop128, label %tail

loop128:
  %dp = phi ptr [ %d0, %large ], [ %dn, %loop128 ]
  %rem = phi i64 [ %rem0, %large ], [ %remn, %loop128 ]
  store <32 x i8> %vec, ptr %dp, align 32
  %dp1 = getelementptr i8, ptr %dp, i64 32
  store <32 x i8> %vec, ptr %dp1, align 32
  %dp2 = getelementptr i8, ptr %dp, i64 64
  store <32 x i8> %vec, ptr %dp2, align 32
  %dp3 = getelementptr i8, ptr %dp, i64 96
  store <32 x i8> %vec, ptr %dp3, align 32
  %dn = getelementptr i8, ptr %dp, i64 128
  %remn = sub i64 %rem, 128
  %more = icmp uge i64 %remn, 128
  br i1 %more, label %loop128, label %tail

tail:
  %t0o = sub i64 %n, 128
  %t1o = sub i64 %n, 96
  %t2o = sub i64 %n, 64
  %t3o = sub i64 %n, 32
  %td0 = getelementptr i8, ptr %dst, i64 %t0o
  %td1 = getelementptr i8, ptr %dst, i64 %t1o
  %td2 = getelementptr i8, ptr %dst, i64 %t2o
  %td3 = getelementptr i8, ptr %dst, i64 %t3o
  store <32 x i8> %vec, ptr %td0, align 1
  store <32 x i8> %vec, ptr %td1, align 1
  store <32 x i8> %vec, ptr %td2, align 1
  store <32 x i8> %vec, ptr %td3, align 1
  ret ptr %dst
}

define internal void @__npk_set_small(ptr %dst, i8 %b, i64 %n) alwaysinline "no-builtins" null_pointer_is_valid {
entry:
  %bz = zext i8 %b to i64
  %w = mul i64 %bz, 72340172838076673
  %gt16 = icmp ugt i64 %n, 16
  br i1 %gt16, label %sz_vec, label %le16

sz_vec:
  %v0 = insertelement <2 x i64> poison, i64 %w, i32 0
  %vec = insertelement <2 x i64> %v0, i64 %w, i32 1
  %gt32 = icmp ugt i64 %n, 32
  br i1 %gt32, label %sz64, label %sz32

sz64:
  store <2 x i64> %vec, ptr %dst, align 1
  %ud1 = getelementptr i8, ptr %dst, i64 16
  store <2 x i64> %vec, ptr %ud1, align 1
  %uo2 = sub i64 %n, 32
  %ud2 = getelementptr i8, ptr %dst, i64 %uo2
  store <2 x i64> %vec, ptr %ud2, align 1
  %uo3 = sub i64 %n, 16
  %ud3 = getelementptr i8, ptr %dst, i64 %uo3
  store <2 x i64> %vec, ptr %ud3, align 1
  ret void

sz32:
  store <2 x i64> %vec, ptr %dst, align 1
  %o1 = sub i64 %n, 16
  %d1 = getelementptr i8, ptr %dst, i64 %o1
  store <2 x i64> %vec, ptr %d1, align 1
  ret void

le16:
  %ge8 = icmp uge i64 %n, 8
  br i1 %ge8, label %sz16, label %lt8

sz16:
  store i64 %w, ptr %dst, align 1
  %qo = sub i64 %n, 8
  %qd = getelementptr i8, ptr %dst, i64 %qo
  store i64 %w, ptr %qd, align 1
  ret void

lt8:
  %ge4 = icmp uge i64 %n, 4
  br i1 %ge4, label %sz7, label %lt4

sz7:
  %w32 = trunc i64 %w to i32
  store i32 %w32, ptr %dst, align 1
  %wo = sub i64 %n, 4
  %wd = getelementptr i8, ptr %dst, i64 %wo
  store i32 %w32, ptr %wd, align 1
  ret void

lt4:
  %ge2 = icmp uge i64 %n, 2
  br i1 %ge2, label %sz3, label %lt2

sz3:
  %w16 = trunc i64 %w to i16
  store i16 %w16, ptr %dst, align 1
  %ho = sub i64 %n, 2
  %hd = getelementptr i8, ptr %dst, i64 %ho
  store i16 %w16, ptr %hd, align 1
  ret void

lt2:
  %eq1 = icmp eq i64 %n, 1
  br i1 %eq1, label %sz1, label %done

sz1:
  store i8 %b, ptr %dst, align 1
  ret void

done:
  ret void
}

define ptr @memset(ptr %dst, i32 %c, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %b = trunc i32 %c to i8
  %small = icmp ule i64 %n, 64
  br i1 %small, label %do_small, label %large

do_small:
  call void @__npk_set_small(ptr %dst, i8 %b, i64 %n)
  ret ptr %dst

large:
  %c0 = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %uninit = icmp eq i32 %c0, 0
  br i1 %uninit, label %probe, label %have

probe:
  %c1 = call i32 @__npk_bytes_detect_cpu()
  br label %have

have:
  %caps = phi i32 [ %c0, %large ], [ %c1, %probe ]
  %a = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %a, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  %r1 = tail call ptr @__npk_memset_avx2(ptr %dst, i8 %b, i64 %n)
  ret ptr %r1

sse2:
  %r2 = tail call ptr @__npk_memset_sse2(ptr %dst, i8 %b, i64 %n)
  ret ptr %r2
}

define ptr @memset_explicit(ptr %dst, i32 %c, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %b = trunc i32 %c to i8
  %small = icmp ule i64 %n, 64
  br i1 %small, label %do_small, label %large

do_small:
  call void @__npk_set_small(ptr %dst, i8 %b, i64 %n)
  call void asm sideeffect "", "r,~{memory}"(ptr %dst)
  ret ptr %dst

large:
  %c0 = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %uninit = icmp eq i32 %c0, 0
  br i1 %uninit, label %probe, label %have

probe:
  %c1 = call i32 @__npk_bytes_detect_cpu()
  br label %have

have:
  %caps = phi i32 [ %c0, %large ], [ %c1, %probe ]
  %a = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %a, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  %r1 = call ptr @__npk_memset_avx2(ptr %dst, i8 %b, i64 %n)
  br label %barrier

sse2:
  %r2 = call ptr @__npk_memset_sse2(ptr %dst, i8 %b, i64 %n)
  br label %barrier

barrier:
  call void asm sideeffect "", "r,~{memory}"(ptr %dst)
  ret ptr %dst
}

; ---------- memcmp ----------

define internal i32 @__npk_memcmp_sse2(ptr %a, ptr %b, i64 %n) noinline "no-builtins" null_pointer_is_valid {
entry:
  %has64 = icmp uge i64 %n, 64
  br i1 %has64, label %loop64, label %loop16_entry

loop64:
  %i64 = phi i64 [ 0, %entry ], [ %i64n, %loop64_next ]
  %pa0 = getelementptr i8, ptr %a, i64 %i64
  %pb0 = getelementptr i8, ptr %b, i64 %i64
  %va0 = load <16 x i8>, ptr %pa0, align 1
  %vb0 = load <16 x i8>, ptr %pb0, align 1
  %eq0 = icmp eq <16 x i8> %va0, %vb0
  %pa1 = getelementptr i8, ptr %pa0, i64 16
  %pb1 = getelementptr i8, ptr %pb0, i64 16
  %va1 = load <16 x i8>, ptr %pa1, align 1
  %vb1 = load <16 x i8>, ptr %pb1, align 1
  %eq1 = icmp eq <16 x i8> %va1, %vb1
  %pa2 = getelementptr i8, ptr %pa0, i64 32
  %pb2 = getelementptr i8, ptr %pb0, i64 32
  %va2 = load <16 x i8>, ptr %pa2, align 1
  %vb2 = load <16 x i8>, ptr %pb2, align 1
  %eq2 = icmp eq <16 x i8> %va2, %vb2
  %pa3 = getelementptr i8, ptr %pa0, i64 48
  %pb3 = getelementptr i8, ptr %pb0, i64 48
  %va3 = load <16 x i8>, ptr %pa3, align 1
  %vb3 = load <16 x i8>, ptr %pb3, align 1
  %eq3 = icmp eq <16 x i8> %va3, %vb3
  %e01 = and <16 x i1> %eq0, %eq1
  %e23 = and <16 x i1> %eq2, %eq3
  %eall = and <16 x i1> %e01, %e23
  %es = sext <16 x i1> %eall to <16 x i8>
  %mall = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %es)
  %allsame = icmp eq i32 %mall, 65535
  br i1 %allsame, label %loop64_next, label %find64

loop64_next:
  %i64n = add i64 %i64, 64
  %rem64 = sub i64 %n, %i64n
  %more64 = icmp uge i64 %rem64, 64
  br i1 %more64, label %loop64, label %loop16_entry

find64:
  %fs0 = sext <16 x i1> %eq0 to <16 x i8>
  %m0 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %fs0)
  %ne0 = xor i32 %m0, 65535
  %h0 = icmp ne i32 %ne0, 0
  br i1 %h0, label %diff, label %f1

f1:
  %fs1 = sext <16 x i1> %eq1 to <16 x i8>
  %m1 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %fs1)
  %ne1 = xor i32 %m1, 65535
  %h1 = icmp ne i32 %ne1, 0
  br i1 %h1, label %diff1, label %f2

f2:
  %fs2 = sext <16 x i1> %eq2 to <16 x i8>
  %m2 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %fs2)
  %ne2 = xor i32 %m2, 65535
  %h2 = icmp ne i32 %ne2, 0
  br i1 %h2, label %diff2, label %f3

f3:
  %fs3 = sext <16 x i1> %eq3 to <16 x i8>
  %m3 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %fs3)
  %ne3 = xor i32 %m3, 65535
  br label %diff3

diff1:
  %off1 = add i64 %i64, 16
  br label %diff_join

diff2:
  %off2 = add i64 %i64, 32
  br label %diff_join

diff3:
  %off3 = add i64 %i64, 48
  br label %diff_join

diff:
  br label %diff_join

loop16_entry:
  %i16_0 = phi i64 [ 0, %entry ], [ %i64n, %loop64_next ]
  %rem16_0 = sub i64 %n, %i16_0
  %has16 = icmp uge i64 %rem16_0, 16
  br i1 %has16, label %loop16, label %tail_chk

loop16:
  %i16 = phi i64 [ %i16_0, %loop16_entry ], [ %i16n, %loop16_next ]
  %qa = getelementptr i8, ptr %a, i64 %i16
  %qb = getelementptr i8, ptr %b, i64 %i16
  %qva = load <16 x i8>, ptr %qa, align 1
  %qvb = load <16 x i8>, ptr %qb, align 1
  %qeq = icmp eq <16 x i8> %qva, %qvb
  %qs = sext <16 x i1> %qeq to <16 x i8>
  %qm = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %qs)
  %qne = xor i32 %qm, 65535
  %qhit = icmp ne i32 %qne, 0
  br i1 %qhit, label %diff_join, label %loop16_next

loop16_next:
  %i16n = add i64 %i16, 16
  %rem16 = sub i64 %n, %i16n
  %more16 = icmp uge i64 %rem16, 16
  br i1 %more16, label %loop16, label %tail_chk

tail_chk:
  %cur = phi i64 [ %i16_0, %loop16_entry ], [ %i16n, %loop16_next ]
  %done = icmp eq i64 %cur, %n
  br i1 %done, label %equal, label %tail

tail:
  %to = sub i64 %n, 16
  %ta = getelementptr i8, ptr %a, i64 %to
  %tb = getelementptr i8, ptr %b, i64 %to
  %tva = load <16 x i8>, ptr %ta, align 1
  %tvb = load <16 x i8>, ptr %tb, align 1
  %teq = icmp eq <16 x i8> %tva, %tvb
  %ts = sext <16 x i1> %teq to <16 x i8>
  %tm = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %ts)
  %tne = xor i32 %tm, 65535
  %thit = icmp ne i32 %tne, 0
  br i1 %thit, label %diff_join, label %equal

diff_join:
  %base = phi i64 [ %i64, %diff ], [ %off1, %diff1 ], [ %off2, %diff2 ], [ %off3, %diff3 ], [ %i16, %loop16 ], [ %to, %tail ]
  %mask = phi i32 [ %ne0, %diff ], [ %ne1, %diff1 ], [ %ne2, %diff2 ], [ %ne3, %diff3 ], [ %qne, %loop16 ], [ %tne, %tail ]
  %tz = call i32 @llvm.cttz.i32(i32 %mask, i1 true)
  %tz64 = zext i32 %tz to i64
  %pos = add i64 %base, %tz64
  %da = getelementptr i8, ptr %a, i64 %pos
  %db = getelementptr i8, ptr %b, i64 %pos
  %ba = load i8, ptr %da, align 1
  %bb = load i8, ptr %db, align 1
  %ia = zext i8 %ba to i32
  %ib = zext i8 %bb to i32
  %res = sub i32 %ia, %ib
  ret i32 %res

equal:
  ret i32 0
}

define internal i32 @__npk_memcmp_avx2(ptr %a, ptr %b, i64 %n) noinline "target-features"="+avx2,+bmi" "no-builtins" null_pointer_is_valid {
entry:
  %has128 = icmp uge i64 %n, 128
  br i1 %has128, label %loop128, label %loop32_entry

loop128:
  %i128 = phi i64 [ 0, %entry ], [ %i128n, %loop128_next ]
  %pa0 = getelementptr i8, ptr %a, i64 %i128
  %pb0 = getelementptr i8, ptr %b, i64 %i128
  %va0 = load <32 x i8>, ptr %pa0, align 1
  %vb0 = load <32 x i8>, ptr %pb0, align 1
  %eq0 = icmp eq <32 x i8> %va0, %vb0
  %pa1 = getelementptr i8, ptr %pa0, i64 32
  %pb1 = getelementptr i8, ptr %pb0, i64 32
  %va1 = load <32 x i8>, ptr %pa1, align 1
  %vb1 = load <32 x i8>, ptr %pb1, align 1
  %eq1 = icmp eq <32 x i8> %va1, %vb1
  %pa2 = getelementptr i8, ptr %pa0, i64 64
  %pb2 = getelementptr i8, ptr %pb0, i64 64
  %va2 = load <32 x i8>, ptr %pa2, align 1
  %vb2 = load <32 x i8>, ptr %pb2, align 1
  %eq2 = icmp eq <32 x i8> %va2, %vb2
  %pa3 = getelementptr i8, ptr %pa0, i64 96
  %pb3 = getelementptr i8, ptr %pb0, i64 96
  %va3 = load <32 x i8>, ptr %pa3, align 1
  %vb3 = load <32 x i8>, ptr %pb3, align 1
  %eq3 = icmp eq <32 x i8> %va3, %vb3
  %e01 = and <32 x i1> %eq0, %eq1
  %e23 = and <32 x i1> %eq2, %eq3
  %eall = and <32 x i1> %e01, %e23
  %es = sext <32 x i1> %eall to <32 x i8>
  %mall = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %es)
  %allsame = icmp eq i32 %mall, -1
  br i1 %allsame, label %loop128_next, label %find128

loop128_next:
  %i128n = add i64 %i128, 128
  %rem128 = sub i64 %n, %i128n
  %more128 = icmp uge i64 %rem128, 128
  br i1 %more128, label %loop128, label %loop32_entry

find128:
  %s0 = sext <32 x i1> %eq0 to <32 x i8>
  %m0 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s0)
  %ne0 = xor i32 %m0, -1
  %h0 = icmp ne i32 %ne0, 0
  br i1 %h0, label %diff0, label %f1

f1:
  %s1 = sext <32 x i1> %eq1 to <32 x i8>
  %m1 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s1)
  %ne1 = xor i32 %m1, -1
  %h1 = icmp ne i32 %ne1, 0
  br i1 %h1, label %diff1, label %f2

f2:
  %s2 = sext <32 x i1> %eq2 to <32 x i8>
  %m2 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s2)
  %ne2 = xor i32 %m2, -1
  %h2 = icmp ne i32 %ne2, 0
  br i1 %h2, label %diff2, label %f3

f3:
  %s3 = sext <32 x i1> %eq3 to <32 x i8>
  %m3 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s3)
  %ne3 = xor i32 %m3, -1
  %off3 = add i64 %i128, 96
  br label %diff_join

diff0:
  br label %diff_join

diff1:
  %off1 = add i64 %i128, 32
  br label %diff_join

diff2:
  %off2 = add i64 %i128, 64
  br label %diff_join

loop32_entry:
  %i32_0 = phi i64 [ 0, %entry ], [ %i128n, %loop128_next ]
  %rem32_0 = sub i64 %n, %i32_0
  %has32 = icmp uge i64 %rem32_0, 32
  br i1 %has32, label %loop32, label %tail_chk

loop32:
  %i32 = phi i64 [ %i32_0, %loop32_entry ], [ %i32n, %loop32_next ]
  %qa = getelementptr i8, ptr %a, i64 %i32
  %qb = getelementptr i8, ptr %b, i64 %i32
  %qva = load <32 x i8>, ptr %qa, align 1
  %qvb = load <32 x i8>, ptr %qb, align 1
  %qeq = icmp eq <32 x i8> %qva, %qvb
  %qs = sext <32 x i1> %qeq to <32 x i8>
  %qm = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %qs)
  %qne = xor i32 %qm, -1
  %qhit = icmp ne i32 %qne, 0
  br i1 %qhit, label %diff_join, label %loop32_next

loop32_next:
  %i32n = add i64 %i32, 32
  %rem32 = sub i64 %n, %i32n
  %more32 = icmp uge i64 %rem32, 32
  br i1 %more32, label %loop32, label %tail_chk

tail_chk:
  %cur = phi i64 [ %i32_0, %loop32_entry ], [ %i32n, %loop32_next ]
  %done = icmp eq i64 %cur, %n
  br i1 %done, label %equal, label %tail

tail:
  %to = sub i64 %n, 32
  %ta = getelementptr i8, ptr %a, i64 %to
  %tb = getelementptr i8, ptr %b, i64 %to
  %tva = load <32 x i8>, ptr %ta, align 1
  %tvb = load <32 x i8>, ptr %tb, align 1
  %teq = icmp eq <32 x i8> %tva, %tvb
  %ts = sext <32 x i1> %teq to <32 x i8>
  %tm = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %ts)
  %tne = xor i32 %tm, -1
  %thit = icmp ne i32 %tne, 0
  br i1 %thit, label %diff_join, label %equal

diff_join:
  %base = phi i64 [ %i128, %diff0 ], [ %off1, %diff1 ], [ %off2, %diff2 ], [ %off3, %f3 ], [ %i32, %loop32 ], [ %to, %tail ]
  %mask = phi i32 [ %ne0, %diff0 ], [ %ne1, %diff1 ], [ %ne2, %diff2 ], [ %ne3, %f3 ], [ %qne, %loop32 ], [ %tne, %tail ]
  %tz = call i32 @llvm.cttz.i32(i32 %mask, i1 true)
  %tz64 = zext i32 %tz to i64
  %pos = add i64 %base, %tz64
  %da = getelementptr i8, ptr %a, i64 %pos
  %db = getelementptr i8, ptr %b, i64 %pos
  %ba = load i8, ptr %da, align 1
  %bb = load i8, ptr %db, align 1
  %ia = zext i8 %ba to i32
  %ib = zext i8 %bb to i32
  %res = sub i32 %ia, %ib
  ret i32 %res

equal:
  ret i32 0
}

; Clang emits bcmp for an equality test. The name belongs to the program in ISO C.
@bcmp = weak alias i32 (ptr, ptr, i64), ptr @memcmp

; The BSD names of memset and memmove, also free for programs to define.
define weak void @bzero(ptr %p, i64 %n) "no-builtins" null_pointer_is_valid {
  %r = tail call ptr @memset(ptr %p, i32 0, i64 %n)
  ret void
}
define weak void @bcopy(ptr %src, ptr %dst, i64 %n) "no-builtins" null_pointer_is_valid {
  %r = tail call ptr @memmove(ptr %dst, ptr %src, i64 %n)
  ret void
}

define i32 @memcmp(ptr %a, ptr %b, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %gt32 = icmp ugt i64 %n, 32
  br i1 %gt32, label %large, label %le32

le32:
  %gt16 = icmp ugt i64 %n, 16
  br i1 %gt16, label %sz32, label %le16

sz32:
  %va0 = load <16 x i8>, ptr %a, align 1
  %vb0 = load <16 x i8>, ptr %b, align 1
  %eq0 = icmp eq <16 x i8> %va0, %vb0
  %s0 = sext <16 x i1> %eq0 to <16 x i8>
  %m0 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %s0)
  %ne0 = xor i32 %m0, 65535
  %h0 = icmp ne i32 %ne0, 0
  br i1 %h0, label %diff_vec, label %sz32_hi

sz32_hi:
  %o1 = sub i64 %n, 16
  %pa1 = getelementptr i8, ptr %a, i64 %o1
  %pb1 = getelementptr i8, ptr %b, i64 %o1
  %va1 = load <16 x i8>, ptr %pa1, align 1
  %vb1 = load <16 x i8>, ptr %pb1, align 1
  %eq1 = icmp eq <16 x i8> %va1, %vb1
  %s1 = sext <16 x i1> %eq1 to <16 x i8>
  %m1 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %s1)
  %ne1 = xor i32 %m1, 65535
  %h1 = icmp ne i32 %ne1, 0
  br i1 %h1, label %diff_vec, label %equal

diff_vec:
  %vbase = phi i64 [ 0, %sz32 ], [ %o1, %sz32_hi ]
  %vmask = phi i32 [ %ne0, %sz32 ], [ %ne1, %sz32_hi ]
  %vtz = call i32 @llvm.cttz.i32(i32 %vmask, i1 true)
  %vtz64 = zext i32 %vtz to i64
  %vpos = add i64 %vbase, %vtz64
  br label %ret_at

le16:
  %ge8 = icmp uge i64 %n, 8
  br i1 %ge8, label %sz16, label %lt8

sz16:
  %qa0 = load i64, ptr %a, align 1
  %qb0 = load i64, ptr %b, align 1
  %qx0 = xor i64 %qa0, %qb0
  %qh0 = icmp ne i64 %qx0, 0
  br i1 %qh0, label %diff_q, label %sz16_hi

sz16_hi:
  %qo = sub i64 %n, 8
  %qa1p = getelementptr i8, ptr %a, i64 %qo
  %qb1p = getelementptr i8, ptr %b, i64 %qo
  %qa1 = load i64, ptr %qa1p, align 1
  %qb1 = load i64, ptr %qb1p, align 1
  %qx1 = xor i64 %qa1, %qb1
  %qh1 = icmp ne i64 %qx1, 0
  br i1 %qh1, label %diff_q, label %equal

diff_q:
  %qbase = phi i64 [ 0, %sz16 ], [ %qo, %sz16_hi ]
  %qx = phi i64 [ %qx0, %sz16 ], [ %qx1, %sz16_hi ]
  %qtz = call i64 @llvm.cttz.i64(i64 %qx, i1 true)
  %qoff = lshr i64 %qtz, 3
  %qpos = add i64 %qbase, %qoff
  br label %ret_at

lt8:
  %ge4 = icmp uge i64 %n, 4
  br i1 %ge4, label %sz7, label %lt4

sz7:
  %wa0 = load i32, ptr %a, align 1
  %wb0 = load i32, ptr %b, align 1
  %wx0 = xor i32 %wa0, %wb0
  %wh0 = icmp ne i32 %wx0, 0
  br i1 %wh0, label %diff_w, label %sz7_hi

sz7_hi:
  %wo = sub i64 %n, 4
  %wa1p = getelementptr i8, ptr %a, i64 %wo
  %wb1p = getelementptr i8, ptr %b, i64 %wo
  %wa1 = load i32, ptr %wa1p, align 1
  %wb1 = load i32, ptr %wb1p, align 1
  %wx1 = xor i32 %wa1, %wb1
  %wh1 = icmp ne i32 %wx1, 0
  br i1 %wh1, label %diff_w, label %equal

diff_w:
  %wbase = phi i64 [ 0, %sz7 ], [ %wo, %sz7_hi ]
  %wx = phi i32 [ %wx0, %sz7 ], [ %wx1, %sz7_hi ]
  %wtz = call i32 @llvm.cttz.i32(i32 %wx, i1 true)
  %woff32 = lshr i32 %wtz, 3
  %woff = zext i32 %woff32 to i64
  %wpos = add i64 %wbase, %woff
  br label %ret_at

lt4:
  %eq0n = icmp eq i64 %n, 0
  br i1 %eq0n, label %equal, label %b0

b0:
  %c0a = load i8, ptr %a, align 1
  %c0b = load i8, ptr %b, align 1
  %d0 = icmp ne i8 %c0a, %c0b
  br i1 %d0, label %ret_b0, label %b1_chk

ret_b0:
  %i0a = zext i8 %c0a to i32
  %i0b = zext i8 %c0b to i32
  %r0 = sub i32 %i0a, %i0b
  ret i32 %r0

b1_chk:
  %gt1 = icmp ugt i64 %n, 1
  br i1 %gt1, label %b1, label %equal

b1:
  %p1a = getelementptr i8, ptr %a, i64 1
  %p1b = getelementptr i8, ptr %b, i64 1
  %c1a = load i8, ptr %p1a, align 1
  %c1b = load i8, ptr %p1b, align 1
  %d1 = icmp ne i8 %c1a, %c1b
  br i1 %d1, label %ret_b1, label %b2_chk

ret_b1:
  %i1a = zext i8 %c1a to i32
  %i1b = zext i8 %c1b to i32
  %r1b = sub i32 %i1a, %i1b
  ret i32 %r1b

b2_chk:
  %gt2 = icmp ugt i64 %n, 2
  br i1 %gt2, label %b2, label %equal

b2:
  %p2a = getelementptr i8, ptr %a, i64 2
  %p2b = getelementptr i8, ptr %b, i64 2
  %c2a = load i8, ptr %p2a, align 1
  %c2b = load i8, ptr %p2b, align 1
  %i2a = zext i8 %c2a to i32
  %i2b = zext i8 %c2b to i32
  %r2b = sub i32 %i2a, %i2b
  ret i32 %r2b

ret_at:
  %pos = phi i64 [ %vpos, %diff_vec ], [ %qpos, %diff_q ], [ %wpos, %diff_w ]
  %ra = getelementptr i8, ptr %a, i64 %pos
  %rb = getelementptr i8, ptr %b, i64 %pos
  %ba = load i8, ptr %ra, align 1
  %bb = load i8, ptr %rb, align 1
  %ia = zext i8 %ba to i32
  %ib = zext i8 %bb to i32
  %res = sub i32 %ia, %ib
  ret i32 %res

equal:
  ret i32 0

large:
  %caps0 = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %uninit = icmp eq i32 %caps0, 0
  br i1 %uninit, label %probe, label %have

probe:
  %caps1 = call i32 @__npk_bytes_detect_cpu()
  br label %have

have:
  %caps = phi i32 [ %caps0, %large ], [ %caps1, %probe ]
  %f = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %f, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  %ra2 = tail call i32 @__npk_memcmp_avx2(ptr %a, ptr %b, i64 %n)
  ret i32 %ra2

sse2:
  %rs2 = tail call i32 @__npk_memcmp_sse2(ptr %a, ptr %b, i64 %n)
  ret i32 %rs2
}

; ---------- memchr (aligned, strictly page-guard safe) ----------

define internal ptr @__npk_memchr_sse2(ptr %s, i8 %b, i64 %n) noinline "no-builtins" null_pointer_is_valid {
entry:
  %ins = insertelement <16 x i8> poison, i8 %b, i32 0
  %needle = shufflevector <16 x i8> %ins, <16 x i8> poison, <16 x i32> zeroinitializer
  %addr = ptrtoint ptr %s to i64
  %mis64 = and i64 %addr, 15
  %aligned_i = and i64 %addr, -16
  %aligned = inttoptr i64 %aligned_i to ptr
  %v0 = load <16 x i8>, ptr %aligned, align 16
  %eq0 = icmp eq <16 x i8> %v0, %needle
  %s0 = sext <16 x i1> %eq0 to <16 x i8>
  %m0_raw = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %s0)
  %mis32 = trunc i64 %mis64 to i32
  %m0 = lshr i32 %m0_raw, %mis32
  %h0 = icmp ne i32 %m0, 0
  br i1 %h0, label %first_hit, label %after_first

first_hit:
  %tz0 = call i32 @llvm.cttz.i32(i32 %m0, i1 true)
  %off0 = zext i32 %tz0 to i64
  %in0 = icmp ult i64 %off0, %n
  %p0 = getelementptr i8, ptr %s, i64 %off0
  %r0 = select i1 %in0, ptr %p0, ptr null
  ret ptr %r0

after_first:
  %avail0 = sub i64 16, %mis64
  %done0 = icmp ule i64 %n, %avail0
  br i1 %done0, label %not_found, label %align64_entry

align64_entry:
  %p1 = getelementptr i8, ptr %aligned, i64 16
  %rem1 = sub i64 %n, %avail0
  br label %align64

align64:
  %pa = phi ptr [ %p1, %align64_entry ], [ %pa_n, %align64_cont ]
  %ra = phi i64 [ %rem1, %align64_entry ], [ %ra_n, %align64_cont ]
  %pai = ptrtoint ptr %pa to i64
  %mod64 = and i64 %pai, 63
  %is64 = icmp eq i64 %mod64, 0
  %can64 = icmp uge i64 %ra, 64
  %go64 = and i1 %is64, %can64
  br i1 %go64, label %loop64, label %step16

step16:
  %va = load <16 x i8>, ptr %pa, align 16
  %eqa = icmp eq <16 x i8> %va, %needle
  %sa = sext <16 x i1> %eqa to <16 x i8>
  %ma = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %sa)
  %ha = icmp ne i32 %ma, 0
  br i1 %ha, label %hit_rem, label %align64_next

align64_next:
  %done_a = icmp ule i64 %ra, 16
  br i1 %done_a, label %not_found, label %align64_cont

align64_cont:
  %pa_n = getelementptr i8, ptr %pa, i64 16
  %ra_n = sub i64 %ra, 16
  br label %align64

; 64-byte aligned: all 4 loads strictly lie in the same 4096-byte page as *p.
loop64:
  %p64 = phi ptr [ %pa, %align64 ], [ %p64n, %loop64_next ]
  %r64 = phi i64 [ %ra, %align64 ], [ %r64n, %loop64_next ]
  %u0 = load <16 x i8>, ptr %p64, align 16
  %q1 = getelementptr i8, ptr %p64, i64 16
  %u1 = load <16 x i8>, ptr %q1, align 16
  %q2 = getelementptr i8, ptr %p64, i64 32
  %u2 = load <16 x i8>, ptr %q2, align 16
  %q3 = getelementptr i8, ptr %p64, i64 48
  %u3 = load <16 x i8>, ptr %q3, align 16
  %c0 = icmp eq <16 x i8> %u0, %needle
  %c1 = icmp eq <16 x i8> %u1, %needle
  %c2 = icmp eq <16 x i8> %u2, %needle
  %c3 = icmp eq <16 x i8> %u3, %needle
  %o01 = or <16 x i1> %c0, %c1
  %o23 = or <16 x i1> %c2, %c3
  %oall = or <16 x i1> %o01, %o23
  %os = sext <16 x i1> %oall to <16 x i8>
  %mall = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %os)
  %any = icmp ne i32 %mall, 0
  br i1 %any, label %find64, label %loop64_next

loop64_next:
  %p64n = getelementptr i8, ptr %p64, i64 64
  %r64n = sub i64 %r64, 64
  %more64 = icmp uge i64 %r64n, 64
  br i1 %more64, label %loop64, label %tail_chk

find64:
  %fs0 = sext <16 x i1> %c0 to <16 x i8>
  %f0 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %fs0)
  %hf0 = icmp ne i32 %f0, 0
  br i1 %hf0, label %ret64_0, label %chk_f1

chk_f1:
  %fs1 = sext <16 x i1> %c1 to <16 x i8>
  %f1 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %fs1)
  %hf1 = icmp ne i32 %f1, 0
  br i1 %hf1, label %ret64_1, label %chk_f2

chk_f2:
  %fs2 = sext <16 x i1> %c2 to <16 x i8>
  %f2 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %fs2)
  %hf2 = icmp ne i32 %f2, 0
  br i1 %hf2, label %ret64_2, label %ret64_3

ret64_0:
  %t0 = call i32 @llvm.cttz.i32(i32 %f0, i1 true)
  %t0z = zext i32 %t0 to i64
  %rp0 = getelementptr i8, ptr %p64, i64 %t0z
  ret ptr %rp0

ret64_1:
  %t1 = call i32 @llvm.cttz.i32(i32 %f1, i1 true)
  %t1z = zext i32 %t1 to i64
  %rp1 = getelementptr i8, ptr %q1, i64 %t1z
  ret ptr %rp1

ret64_2:
  %t2 = call i32 @llvm.cttz.i32(i32 %f2, i1 true)
  %t2z = zext i32 %t2 to i64
  %rp2 = getelementptr i8, ptr %q2, i64 %t2z
  ret ptr %rp2

ret64_3:
  %fs3 = sext <16 x i1> %c3 to <16 x i8>
  %f3 = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %fs3)
  %t3 = call i32 @llvm.cttz.i32(i32 %f3, i1 true)
  %t3z = zext i32 %t3 to i64
  %rp3 = getelementptr i8, ptr %q3, i64 %t3z
  ret ptr %rp3

tail_chk:
  %has_rem = icmp ne i64 %r64n, 0
  br i1 %has_rem, label %tail16, label %not_found

tail16:
  %pt = phi ptr [ %p64n, %tail_chk ], [ %pt_n, %tail16_cont ]
  %rt = phi i64 [ %r64n, %tail_chk ], [ %rt_n, %tail16_cont ]
  %vt = load <16 x i8>, ptr %pt, align 16
  %eqt = icmp eq <16 x i8> %vt, %needle
  %st = sext <16 x i1> %eqt to <16 x i8>
  %mt = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %st)
  %ht = icmp ne i32 %mt, 0
  br i1 %ht, label %hit_rem, label %tail16_next

tail16_next:
  %done_t = icmp ule i64 %rt, 16
  br i1 %done_t, label %not_found, label %tail16_cont

tail16_cont:
  %pt_n = getelementptr i8, ptr %pt, i64 16
  %rt_n = sub i64 %rt, 16
  br label %tail16

hit_rem:
  %hp = phi ptr [ %pa, %step16 ], [ %pt, %tail16 ]
  %hr = phi i64 [ %ra, %step16 ], [ %rt, %tail16 ]
  %hm = phi i32 [ %ma, %step16 ], [ %mt, %tail16 ]
  %htz = call i32 @llvm.cttz.i32(i32 %hm, i1 true)
  %hoff = zext i32 %htz to i64
  %hin = icmp ult i64 %hoff, %hr
  %hptr = getelementptr i8, ptr %hp, i64 %hoff
  %hres = select i1 %hin, ptr %hptr, ptr null
  ret ptr %hres

not_found:
  ret ptr null
}

define internal ptr @__npk_memchr_avx2(ptr %s, i8 %b, i64 %n) noinline "target-features"="+avx2,+bmi" "no-builtins" null_pointer_is_valid {
entry:
  %ins = insertelement <32 x i8> poison, i8 %b, i32 0
  %needle = shufflevector <32 x i8> %ins, <32 x i8> poison, <32 x i32> zeroinitializer
  %addr = ptrtoint ptr %s to i64
  %mis64 = and i64 %addr, 31
  %aligned_i = and i64 %addr, -32
  %aligned = inttoptr i64 %aligned_i to ptr
  %v0 = load <32 x i8>, ptr %aligned, align 32
  %eq0 = icmp eq <32 x i8> %v0, %needle
  %s0 = sext <32 x i1> %eq0 to <32 x i8>
  %m0_raw = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %s0)
  %mis32 = trunc i64 %mis64 to i32
  %m0 = lshr i32 %m0_raw, %mis32
  %h0 = icmp ne i32 %m0, 0
  br i1 %h0, label %first_hit, label %after_first

first_hit:
  %tz0 = call i32 @llvm.cttz.i32(i32 %m0, i1 true)
  %off0 = zext i32 %tz0 to i64
  %in0 = icmp ult i64 %off0, %n
  %p0 = getelementptr i8, ptr %s, i64 %off0
  %r0 = select i1 %in0, ptr %p0, ptr null
  ret ptr %r0

after_first:
  %avail0 = sub i64 32, %mis64
  %done0 = icmp ule i64 %n, %avail0
  br i1 %done0, label %not_found, label %align128_entry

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
  %eqa = icmp eq <32 x i8> %va, %needle
  %sa = sext <32 x i1> %eqa to <32 x i8>
  %ma = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %sa)
  %ha = icmp ne i32 %ma, 0
  br i1 %ha, label %hit_rem, label %align128_next

align128_next:
  %done_a = icmp ule i64 %ra, 32
  br i1 %done_a, label %not_found, label %align128_cont

align128_cont:
  %pa_n = getelementptr i8, ptr %pa, i64 32
  %ra_n = sub i64 %ra, 32
  br label %align128

; 128-byte aligned: all 4 loads strictly lie in the same 4096-byte page as *p.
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
  %c0 = icmp eq <32 x i8> %u0, %needle
  %c1 = icmp eq <32 x i8> %u1, %needle
  %c2 = icmp eq <32 x i8> %u2, %needle
  %c3 = icmp eq <32 x i8> %u3, %needle
  %o01 = or <32 x i1> %c0, %c1
  %o23 = or <32 x i1> %c2, %c3
  %oall = or <32 x i1> %o01, %o23
  %os = sext <32 x i1> %oall to <32 x i8>
  %mall = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %os)
  %any = icmp ne i32 %mall, 0
  br i1 %any, label %find128, label %loop128_next

loop128_next:
  %p128n = getelementptr i8, ptr %p128, i64 128
  %r128n = sub i64 %r128, 128
  %more128 = icmp uge i64 %r128n, 128
  br i1 %more128, label %loop128, label %tail_chk

find128:
  %fs0 = sext <32 x i1> %c0 to <32 x i8>
  %f0 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %fs0)
  %hf0 = icmp ne i32 %f0, 0
  br i1 %hf0, label %ret128_0, label %chk_f1

chk_f1:
  %fs1 = sext <32 x i1> %c1 to <32 x i8>
  %f1 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %fs1)
  %hf1 = icmp ne i32 %f1, 0
  br i1 %hf1, label %ret128_1, label %chk_f2

chk_f2:
  %fs2 = sext <32 x i1> %c2 to <32 x i8>
  %f2 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %fs2)
  %hf2 = icmp ne i32 %f2, 0
  br i1 %hf2, label %ret128_2, label %ret128_3

ret128_0:
  %t0 = call i32 @llvm.cttz.i32(i32 %f0, i1 true)
  %t0z = zext i32 %t0 to i64
  %rp0 = getelementptr i8, ptr %p128, i64 %t0z
  ret ptr %rp0

ret128_1:
  %t1 = call i32 @llvm.cttz.i32(i32 %f1, i1 true)
  %t1z = zext i32 %t1 to i64
  %rp1 = getelementptr i8, ptr %q1, i64 %t1z
  ret ptr %rp1

ret128_2:
  %t2 = call i32 @llvm.cttz.i32(i32 %f2, i1 true)
  %t2z = zext i32 %t2 to i64
  %rp2 = getelementptr i8, ptr %q2, i64 %t2z
  ret ptr %rp2

ret128_3:
  %fs3 = sext <32 x i1> %c3 to <32 x i8>
  %f3 = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %fs3)
  %t3 = call i32 @llvm.cttz.i32(i32 %f3, i1 true)
  %t3z = zext i32 %t3 to i64
  %rp3 = getelementptr i8, ptr %q3, i64 %t3z
  ret ptr %rp3

tail_chk:
  %has_rem = icmp ne i64 %r128n, 0
  br i1 %has_rem, label %tail32, label %not_found

tail32:
  %pt = phi ptr [ %p128n, %tail_chk ], [ %pt_n, %tail32_cont ]
  %rt = phi i64 [ %r128n, %tail_chk ], [ %rt_n, %tail32_cont ]
  %vt = load <32 x i8>, ptr %pt, align 32
  %eqt = icmp eq <32 x i8> %vt, %needle
  %st = sext <32 x i1> %eqt to <32 x i8>
  %mt = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %st)
  %ht = icmp ne i32 %mt, 0
  br i1 %ht, label %hit_rem, label %tail32_next

tail32_next:
  %done_t = icmp ule i64 %rt, 32
  br i1 %done_t, label %not_found, label %tail32_cont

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
  %hptr = getelementptr i8, ptr %hp, i64 %hoff
  %hres = select i1 %hin, ptr %hptr, ptr null
  ret ptr %hres

not_found:
  ret ptr null
}

define internal ptr @__npk_memchr_impl(ptr %s, i32 %c, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %empty = icmp eq i64 %n, 0
  br i1 %empty, label %ret_null, label %go

ret_null:
  ret ptr null

go:
  %b = trunc i32 %c to i8
  %c0 = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %uninit = icmp eq i32 %c0, 0
  br i1 %uninit, label %probe, label %have

probe:
  %c1 = call i32 @__npk_bytes_detect_cpu()
  br label %have

have:
  %caps = phi i32 [ %c0, %go ], [ %c1, %probe ]
  %a = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %a, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  %r1 = tail call ptr @__npk_memchr_avx2(ptr %s, i8 %b, i64 %n)
  ret ptr %r1

sse2:
  %r2 = tail call ptr @__npk_memchr_sse2(ptr %s, i8 %b, i64 %n)
  ret ptr %r2
}

define ptr @memchr(ptr %s, i32 %c, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %r = tail call ptr @__npk_memchr_impl(ptr %s, i32 %c, i64 %n)
  ret ptr %r
}

; ---------- memrchr (strictly in [s, s+n)) ----------

define internal ptr @__npk_memrchr_sse2(ptr %s, i8 %b, i64 %n) noinline "no-builtins" null_pointer_is_valid {
entry:
  %ins = insertelement <16 x i8> poison, i8 %b, i32 0
  %needle = shufflevector <16 x i8> %ins, <16 x i8> poison, <16 x i32> zeroinitializer
  %has16 = icmp uge i64 %n, 16
  br i1 %has16, label %loop16, label %scalar_chk

loop16:
  %rem = phi i64 [ %n, %entry ], [ %remn, %loop16_next ]
  %remn = sub i64 %rem, 16
  %p = getelementptr i8, ptr %s, i64 %remn
  %v = load <16 x i8>, ptr %p, align 1
  %eq = icmp eq <16 x i8> %v, %needle
  %sv = sext <16 x i1> %eq to <16 x i8>
  %m = call i32 @llvm.x86.sse2.pmovmskb.128(<16 x i8> %sv)
  %hit = icmp ne i32 %m, 0
  br i1 %hit, label %found16, label %loop16_next

loop16_next:
  %more = icmp uge i64 %remn, 16
  br i1 %more, label %loop16, label %scalar_chk

found16:
  %lz = call i32 @llvm.ctlz.i32(i32 %m, i1 true)
  %idx32 = sub i32 31, %lz
  %idx = zext i32 %idx32 to i64
  %res = getelementptr i8, ptr %p, i64 %idx
  ret ptr %res

scalar_chk:
  %srem0 = phi i64 [ %n, %entry ], [ %remn, %loop16_next ]
  %any = icmp ne i64 %srem0, 0
  br i1 %any, label %scalar, label %not_found

scalar:
  %sr = phi i64 [ %srem0, %scalar_chk ], [ %srn, %scalar_next ]
  %srn = sub i64 %sr, 1
  %sp = getelementptr i8, ptr %s, i64 %srn
  %ch = load i8, ptr %sp, align 1
  %eqs = icmp eq i8 %ch, %b
  br i1 %eqs, label %ret_s, label %scalar_next

scalar_next:
  %smore = icmp ne i64 %srn, 0
  br i1 %smore, label %scalar, label %not_found

ret_s:
  ret ptr %sp

not_found:
  ret ptr null
}

define internal ptr @__npk_memrchr_avx2(ptr %s, i8 %b, i64 %n) noinline "target-features"="+avx2,+bmi" "no-builtins" null_pointer_is_valid {
entry:
  %ins = insertelement <32 x i8> poison, i8 %b, i32 0
  %needle = shufflevector <32 x i8> %ins, <32 x i8> poison, <32 x i32> zeroinitializer
  %has32 = icmp uge i64 %n, 32
  br i1 %has32, label %loop32, label %tail_sse

loop32:
  %rem = phi i64 [ %n, %entry ], [ %remn, %loop32_next ]
  %remn = sub i64 %rem, 32
  %p = getelementptr i8, ptr %s, i64 %remn
  %v = load <32 x i8>, ptr %p, align 1
  %eq = icmp eq <32 x i8> %v, %needle
  %sv = sext <32 x i1> %eq to <32 x i8>
  %m = call i32 @llvm.x86.avx2.pmovmskb(<32 x i8> %sv)
  %hit = icmp ne i32 %m, 0
  br i1 %hit, label %found32, label %loop32_next

loop32_next:
  %more = icmp uge i64 %remn, 32
  br i1 %more, label %loop32, label %tail_sse

found32:
  %lz = call i32 @llvm.ctlz.i32(i32 %m, i1 true)
  %idx32 = sub i32 31, %lz
  %idx = zext i32 %idx32 to i64
  %res = getelementptr i8, ptr %p, i64 %idx
  ret ptr %res

tail_sse:
  %trem = phi i64 [ %n, %entry ], [ %remn, %loop32_next ]
  %done = icmp eq i64 %trem, 0
  br i1 %done, label %not_found, label %scalar

scalar:
  %sr = phi i64 [ %trem, %tail_sse ], [ %srn, %scalar_next ]
  %srn = sub i64 %sr, 1
  %sp = getelementptr i8, ptr %s, i64 %srn
  %ch = load i8, ptr %sp, align 1
  %eqs = icmp eq i8 %ch, %b
  br i1 %eqs, label %ret_s, label %scalar_next

scalar_next:
  %smore = icmp ne i64 %srn, 0
  br i1 %smore, label %scalar, label %not_found

ret_s:
  ret ptr %sp

not_found:
  ret ptr null
}

define ptr @memrchr(ptr %s, i32 %c, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %empty = icmp eq i64 %n, 0
  br i1 %empty, label %ret_null, label %go

ret_null:
  ret ptr null

go:
  %b = trunc i32 %c to i8
  %c0 = load atomic i32, ptr @__npk_cpu_caps monotonic, align 4
  %uninit = icmp eq i32 %c0, 0
  br i1 %uninit, label %probe, label %have

probe:
  %c1 = call i32 @__npk_bytes_detect_cpu()
  br label %have

have:
  %caps = phi i32 [ %c0, %go ], [ %c1, %probe ]
  %a = and i32 %caps, 2
  %use_avx2 = icmp ne i32 %a, 0
  br i1 %use_avx2, label %avx2, label %sse2

avx2:
  %r1 = tail call ptr @__npk_memrchr_avx2(ptr %s, i8 %b, i64 %n)
  ret ptr %r1

sse2:
  %r2 = tail call ptr @__npk_memrchr_sse2(ptr %s, i8 %b, i64 %n)
  ret ptr %r2
}

; ---------- memccpy ----------

define ptr @memccpy(ptr %dst, ptr %src, i32 %c, i64 %n) "no-builtins" null_pointer_is_valid {
entry:
  %empty = icmp eq i64 %n, 0
  br i1 %empty, label %ret_null, label %scan

scan:
  %hit = call ptr @__npk_memchr_impl(ptr %src, i32 %c, i64 %n)
  %found = icmp ne ptr %hit, null
  br i1 %found, label %copy_found, label %copy_all

copy_found:
  %hi = ptrtoint ptr %hit to i64
  %si = ptrtoint ptr %src to i64
  %d = sub i64 %hi, %si
  %len = add i64 %d, 1
  %ign1 = call ptr @__npk_memcpy_impl(ptr %dst, ptr %src, i64 %len)
  %next = getelementptr i8, ptr %dst, i64 %len
  ret ptr %next

copy_all:
  %ign2 = call ptr @__npk_memcpy_impl(ptr %dst, ptr %src, i64 %n)
  ret ptr null

ret_null:
  ret ptr null
}
