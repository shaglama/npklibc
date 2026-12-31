; Two fixed-size stack objects with the same lifetime requirement.
; Inspect external split-stack helpers after lowering with LLVM 20.
target triple = "x86_64-unknown-linux-gnu"
declare void @use_frame(ptr)

define void @conditional(i1 %needed) "split-stack" {
entry:
  br i1 %needed, label %init, label %done
init:
  %frame = alloca { ptr, ptr }, align 8
  call void @use_frame(ptr %frame)
  br label %done
done:
  ret void
}

define void @fixed(i1 %needed) "split-stack" {
entry:
  %frame = alloca { ptr, ptr }, align 8
  br i1 %needed, label %init, label %done
init:
  call void @use_frame(ptr %frame)
  br label %done
done:
  ret void
}
