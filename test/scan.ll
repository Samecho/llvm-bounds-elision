; RUN: %opt -load-pass-plugin=%plugin -passes='bounds-elision,simplifycfg,dce' -verify-each -S %s | %check %s
; RUN: %opt -passes='default<O2>' -verify-each -S %s | %check --check-prefix=BASE %s
; RUN: %opt -load-pass-plugin=%plugin -passes='function(bounds-elision,simplifycfg),default<O2>' -verify-each -S %s | %check --check-prefix=OPT %s

declare void @llvm.trap()

; BASE-LABEL: define i64 @scan
; BASE: icmp ult i64 %index, %len
; BASE: call void @llvm.trap
; OPT-LABEL: define i64 @scan
; OPT-NOT: call void @llvm.trap
; OPT-LABEL: define i64 @barely_short
; CHECK-LABEL: define i64 @scan
; CHECK-NOT: icmp ult i64 %index, %len
; CHECK-NOT: call void @llvm.trap
define i64 @scan(ptr %data, i64 %len, i1 %skip) {
entry:
  %need = select i1 %skip, i64 8192, i64 16384
  %bypass = icmp ult i64 %len, %need
  br i1 %bypass, label %early, label %loop
early:
  ret i64 -1
loop:
  %i = phi i64 [ 0, %entry ], [ %next, %read ]
  %sum = phi i64 [ 0, %entry ], [ %total, %read ]
  %twice = shl i64 %i, 1
  %index = add i64 %twice, 1
  %in = icmp ult i64 %index, %len
  br i1 %in, label %read, label %trap
read:
  %address = getelementptr i32, ptr %data, i64 %index
  %value = load i32, ptr %address, align 4
  %wide = zext i32 %value to i64
  %total = add i64 %sum, %wide
  %next = add nuw nsw i64 %i, 1
  %more = icmp ult i64 %next, 4096
  br i1 %more, label %loop, label %done
done:
  ret i64 %total
trap:
  call void @llvm.trap()
  unreachable
}

; A length of 8191 passes the entry guard but fails at the final index (8191).
; CHECK-LABEL: define i64 @barely_short
; CHECK: %in = icmp ult i64 %index, %len
; CHECK: call void @llvm.trap
define i64 @barely_short(ptr %data, i64 %len) {
entry:
  %short = icmp ult i64 %len, 8191
  br i1 %short, label %early, label %loop
early:
  ret i64 -1
loop:
  %i = phi i64 [ 0, %entry ], [ %next, %read ]
  %sum = phi i64 [ 0, %entry ], [ %total, %read ]
  %twice = shl i64 %i, 1
  %index = add i64 %twice, 1
  %in = icmp ult i64 %index, %len
  br i1 %in, label %read, label %trap
read:
  %address = getelementptr i32, ptr %data, i64 %index
  %value = load i32, ptr %address, align 4
  %wide = zext i32 %value to i64
  %total = add i64 %sum, %wide
  %next = add nuw nsw i64 %i, 1
  %more = icmp ult i64 %next, 4096
  br i1 %more, label %loop, label %done
done:
  ret i64 %total
trap:
  call void @llvm.trap()
  unreachable
}

; CHECK-LABEL: define void @length_from_memory
; CHECK: icmp ult i64 %i, %len
; CHECK: call void @llvm.trap
define void @length_from_memory(ptr %length) {
entry:
  br label %loop
loop:
  %i = phi i64 [ 0, %entry ], [ %next, %good ]
  %len = load volatile i64, ptr %length
  %in = icmp ult i64 %i, %len
  br i1 %in, label %good, label %trap
good:
  %next = add i64 %i, 1
  %more = icmp ult i64 %next, 2
  br i1 %more, label %loop, label %done
done:
  ret void
trap:
  call void @llvm.trap()
  unreachable
}

; CHECK-LABEL: define void @wrap
; CHECK: icmp ult i8 %index, %len
; CHECK: call void @llvm.trap
define void @wrap(i8 %len) {
entry:
  %large = icmp uge i8 %len, -3
  br i1 %large, label %loop, label %done
loop:
  %i = phi i8 [0, %entry], [%next, %step]
  %index = add i8 %i, -4
  %in = icmp ult i8 %index, %len
  br i1 %in, label %step, label %trap
step:
  %next = add i8 %i, 1
  %more = icmp ult i8 %next, 9
  br i1 %more, label %loop, label %done
done:
  ret void
trap:
  call void @llvm.trap()
  unreachable
}
