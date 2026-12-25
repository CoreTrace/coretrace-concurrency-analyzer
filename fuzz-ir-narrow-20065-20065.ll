target datalayout = "e-m:o-i64:64-i128:128-n32:64-S128"
declare void @use()
declare i32 @input()
define internal void @g0(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %b, 127
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i64 127, ptr %i
  %m0 = alloca i64
  store i64 255, ptr %m0
  br label %b0
b0:
  call void @use()
  call void @use()
  %t7 = load i64, ptr %i
  %t8 = add i64 %t7, 256
  store i64 %t8, ptr %i
  %t10 = load i64, ptr %i
  %t11 = trunc i64 %t10 to i8
  %t12 = zext i8 %t11 to i16
  %t13 = load i64, ptr %m0
  %t14 = trunc i64 %t13 to i16
  %t9 = icmp sgt i16 %t12, %t14
  br i1 %t9, label %b2, label %b5
b1:
  call void @use()
  %t21 = load i64, ptr %i
  %t22 = trunc i64 %t21 to i32
  %t23 = load i64, ptr %m0
  %t24 = trunc i64 %t23 to i32
  %t20 = icmp sgt i32 %t22, %t24
  br i1 %t20, label %b3, label %b4
b2:
  call void @use()
  br label %b1
b3:
  %t26 = load i64, ptr %i
  %t27 = trunc i64 %t26 to i32
  %t28 = trunc i32 %t27 to i16
  %t29 = trunc i16 %t28 to i8
  %t30 = load i64, ptr %m0
  %t31 = trunc i64 %t30 to i8
  %t25 = icmp eq i8 %t29, %t31
  br i1 %t25, label %b4, label %b4
b4:
  %t33 = zext i32 %a to i64
  %t34 = trunc i64 %t33 to i8
  %t32 = icmp uge i8 %t34, -128
  br i1 %t32, label %b5, label %b5
b5:
  %t16 = load i64, ptr %i
  %t17 = trunc i64 %t16 to i16
  %t18 = load i64, ptr %m0
  %t19 = trunc i64 %t18 to i16
  %t15 = icmp eq i16 %t17, %t19
  br i1 %t15, label %b6, label %b6
b6:
  ret void
}
define void @f0(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %b, 0
  store i32 %t1, ptr %s0
  store i16 -1, ptr %i
  store i16 255, ptr %j
  %m0 = alloca i32
  store i32 1, ptr %m0
  br label %b0
b0:
  %t2 = load i16, ptr %i
  %t3 = add i16 %t2, 1
  store i16 %t3, ptr %i
  call void @use()
  %t5 = load i16, ptr %j
  %t6 = zext i16 %t5 to i64
  %t4 = icmp ule i64 %t6, 3
  br i1 %t4, label %b3, label %b1
b1:
  call void @g0(i32 3, i32 1)
  br label %b1
b2:
  %t7 = load i16, ptr %j
  %t8 = sext i16 %t7 to i32
  %t9 = add i32 %t8, 256
  %t10 = trunc i32 %t9 to i16
  store i16 %t10, ptr %j
  %t12 = call i32 @input()
  %t11 = icmp slt i32 %t12, 2
  br i1 %t11, label %b3, label %b3
b3:
  ret void
}
define internal void @g1(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 255
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i8 0, ptr %i
  store i8 1, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  call void @use()
  store i32 1, ptr %k
  call void @use()
  %t5 = load i8, ptr %i
  %t4 = icmp sle i8 %t5, 4
  br i1 %t4, label %b4, label %b7
b1:
  call void @use()
  call void @use()
  %t13 = load i32, ptr %k
  %t12 = icmp ule i32 %t13, 2
  br i1 %t12, label %b5, label %b6
b2:
  %t15 = load i32, ptr %k
  %t16 = trunc i32 %t15 to i8
  %t14 = icmp ult i8 %t16, 0
  br i1 %t14, label %b6, label %b3
b3:
  call void @use()
  %t17 = icmp ule i32 %a, 0
  br i1 %t17, label %b4, label %b6
b4:
  %t6 = load i32, ptr %k
  %t7 = sext i32 %t6 to i64
  %t8 = add i64 %t7, 2
  %t9 = trunc i64 %t8 to i32
  store i32 %t9, ptr %k
  %t11 = trunc i32 %a to i16
  %t10 = icmp ule i16 %t11, 0
  br i1 %t10, label %b5, label %b7
b5:
  ret void
b6:
  ret void
b7:
  ret void
}
define void @f1(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 255
  store i32 %t3, ptr %s1
  store i64 127, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i64
  store i64 255, ptr %m0
  %m1 = alloca i32
  store i32 255, ptr %m1
  br label %b0
b0:
  %t4 = load i8, ptr %j
  %t5 = zext i8 %t4 to i64
  %t6 = add i64 %t5, 3
  %t7 = trunc i64 %t6 to i8
  store i8 %t7, ptr %j
  %t9 = load i32, ptr %s1, align 1
  %t10 = trunc i32 %t9 to i16
  %t11 = sext i16 %t10 to i64
  %t8 = icmp sgt i64 %t11, 128
  br i1 %t8, label %b1, label %b2
b1:
  br label %b3
b2:
  %t13 = call i32 @input()
  %t12 = icmp slt i32 %t13, 1
  br i1 %t12, label %b1, label %b2
b3:
  call void @g1(i32 %a, i32 2)
  ret void
}
define internal void @g2(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  store i8 -1, ptr %i
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  %t2 = load i8, ptr %i
  %t3 = add i8 %t2, 1
  store i8 %t3, ptr %i
  call void @use()
  %t5 = load i8, ptr %i
  %t6 = sext i8 %t5 to i16
  %t7 = sext i16 %t6 to i64
  %t8 = load i8, ptr %m0
  %t9 = sext i8 %t8 to i64
  %t4 = icmp ugt i64 %t7, %t9
  br i1 %t4, label %b3, label %b3
b1:
  call void @use()
  store i8 0, ptr %i
  br label %b4
b2:
  call void @use()
  br label %b3
b3:
  br label %b4
b4:
  call void @use()
  %t11 = load i8, ptr %i
  %t10 = icmp uge i8 %t11, -2
  br i1 %t10, label %b3, label %b5
b5:
  call void @use()
  ret void
}
define void @f2(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i8 1, ptr %i
  store i16 1, ptr %j
  %m0 = alloca i32
  store i32 1, ptr %m0
  br label %b0
b0:
  %t3 = load i16, ptr %j
  %t4 = zext i16 %t3 to i32
  %t5 = add i32 %t4, 255
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %j
  %t7 = load i16, ptr %j
  %t8 = add i16 %t7, 3
  store i16 %t8, ptr %j
  %t10 = trunc i32 %b to i8
  %t11 = zext i8 %t10 to i16
  %t12 = sext i16 %t11 to i32
  %t9 = icmp slt i32 %t12, 1
  br i1 %t9, label %b2, label %b3
b1:
  %t15 = load i16, ptr %j
  %t16 = load i16, ptr %j
  br label %b3
b2:
  call void @use()
  %t13 = load i8, ptr %i
  %t14 = add i8 %t13, 1
  store i8 %t14, ptr %i
  br label %b1
b3:
  call void @g2(i32 2, i32 3)
  ret void
}
define void @f3(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i64
  %k = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %a, 256
  store i32 %t1, ptr %s0
  store i8 0, ptr %i
  store i64 1, ptr %j
  store i64 2, ptr %k
  %m0 = alloca i8
  store i8 -1, ptr %m0
  br label %b0
b0:
  %t2 = load i8, ptr %i
  %t3 = add i8 %t2, -1
  store i8 %t3, ptr %i
  %t5 = load i8, ptr %i
  %t6 = load i8, ptr %m0
  %t4 = icmp eq i8 %t5, %t6
  br i1 %t4, label %b2, label %b5
b1:
  %t21 = load i8, ptr %i
  %t23 = call i32 @input()
  %t22 = icmp slt i32 %t23, 2
  br i1 %t22, label %b3, label %b5
b2:
  %t8 = sext i32 %a to i64
  %t9 = trunc i64 %t8 to i16
  %t7 = icmp slt i16 %t9, 1
  br i1 %t7, label %b7, label %b3
b3:
  call void @use()
  %t11 = load i8, ptr %i
  %t12 = load i8, ptr %m0
  %t10 = icmp eq i8 %t11, %t12
  br i1 %t10, label %b3, label %b6
b4:
  call void @use()
  br label %b2
b5:
  %t14 = load i64, ptr %k
  %t15 = trunc i64 %t14 to i32
  %t16 = add i32 %t15, 1
  %t17 = sext i32 %t16 to i64
  store i64 %t17, ptr %k
  %t18 = trunc i64 %t17 to i32
  %t19 = trunc i32 %t18 to i8
  %t20 = load i8, ptr %m0
  %t13 = icmp slt i8 %t19, %t20
  br i1 %t13, label %b1, label %b5
b6:
  %t24 = load i64, ptr %k
  call void @use()
  %t26 = load i64, ptr %j
  %t27 = add i64 %t26, 2
  store i64 %t27, ptr %j
  %t25 = icmp uge i64 0, %t27
  br i1 %t25, label %b7, label %b7
b7:
  ret void
}
define void @f4(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 127, ptr %i
  store i32 254, ptr %j
  store i64 1, ptr %k
  %m0 = alloca i16
  store i16 1, ptr %m0
  %m1 = alloca i64
  store i64 255, ptr %m1
  br label %b0
b0:
  br label %b3
b1:
  br label %b4
b2:
  %t6 = load i32, ptr %i
  call void @use()
  call void @use()
  br label %b4
b3:
  %t3 = load i32, ptr %j
  %t4 = load i32, ptr %i
  %t5 = add i32 %t4, 1
  store i32 %t5, ptr %i
  ret void
b4:
  call void @use()
  %t8 = load i32, ptr %j
  %t9 = trunc i32 %t8 to i16
  %t10 = zext i16 %t9 to i64
  %t11 = trunc i64 %t10 to i8
  %t7 = icmp sgt i8 %t11, 2
  br i1 %t7, label %b5, label %b4
b5:
  %t12 = load i32, ptr %j
  ret void
}
define void @f5(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 256
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i8 1, ptr %i
  store i8 -1, ptr %j
  %m0 = alloca i64
  store i64 3, ptr %m0
  %m1 = alloca i64
  store i64 257, ptr %m1
  br label %b0
b0:
  %t5 = load i8, ptr %j
  %t6 = sext i8 %t5 to i32
  %t7 = add i32 %t6, 256
  %t8 = trunc i32 %t7 to i8
  store i8 %t8, ptr %j
  call void @use()
  %t10 = load i8, ptr %i
  %t11 = add i8 %t10, -1
  store i8 %t11, ptr %i
  %t12 = zext i8 %t11 to i32
  %t9 = icmp sge i32 3, %t12
  br i1 %t9, label %b2, label %b2
b1:
  br label %b2
b2:
  ret void
}
define internal void @g6(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i16 0, ptr %i
  %m0 = alloca i32
  store i32 255, ptr %m0
  %m1 = alloca i16
  store i16 3, ptr %m1
  br label %b0
b0:
  call void @use()
  %t4 = load i16, ptr %i
  %t5 = add i16 %t4, 1
  store i16 %t5, ptr %i
  %t6 = sext i16 %t5 to i32
  %t7 = trunc i32 %t6 to i16
  %t8 = load i32, ptr %m0
  %t9 = trunc i32 %t8 to i16
  %t3 = icmp uge i16 %t9, %t7
  br i1 %t3, label %b1, label %b3
b1:
  %t11 = load i16, ptr %i
  %t12 = zext i16 %t11 to i32
  %t13 = trunc i32 %t12 to i16
  %t14 = zext i16 %t13 to i32
  %t10 = icmp sle i32 %t14, 255
  br i1 %t10, label %b2, label %b2
b2:
  %t15 = load i16, ptr %i
  %t17 = load i16, ptr %i
  %t18 = zext i16 %t17 to i32
  %t16 = icmp uge i32 %t18, 3
  br i1 %t16, label %b3, label %b3
b3:
  call void @use()
  call void @use()
  ret void
}
define void @f6(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i8 0, ptr %i
  store i8 1, ptr %j
  %m0 = alloca i16
  store i16 255, ptr %m0
  br label %b0
b0:
  %t3 = load i8, ptr %j
  %t4 = add i8 %t3, 1
  store i8 %t4, ptr %j
  call void @g6(i32 %b, i32 1)
  %t6 = call i32 @input()
  %t5 = icmp slt i32 %t6, 3
  br i1 %t5, label %b2, label %b6
b1:
  %t22 = trunc i32 %b to i16
  %t23 = zext i16 %t22 to i64
  %t24 = trunc i64 %t23 to i16
  %t21 = icmp sle i16 %t24, 3
  br i1 %t21, label %b4, label %b3
b2:
  %t8 = load i8, ptr %j
  %t9 = sext i8 %t8 to i32
  %t7 = icmp slt i32 %t9, 2
  br i1 %t7, label %b3, label %b6
b3:
  %t14 = load i8, ptr %j
  %t15 = load i8, ptr %j
  %t17 = call i32 @input()
  %t16 = icmp slt i32 %t17, 3
  br i1 %t16, label %b4, label %b6
b4:
  %t19 = trunc i32 %b to i16
  %t20 = sext i16 %t19 to i32
  %t18 = icmp sle i32 %t20, 3
  br i1 %t18, label %b2, label %b6
b5:
  br label %b1
b6:
  %t11 = load i8, ptr %j
  %t12 = load i16, ptr %m0
  %t13 = trunc i16 %t12 to i8
  %t10 = icmp sgt i8 %t13, %t11
  br i1 %t10, label %b2, label %b7
b7:
  ret void
}
define void @f7(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i8 0, ptr %i
  %m0 = alloca i8
  store i8 0, ptr %m0
  br label %b0
b0:
  %t3 = load i8, ptr %i
  %t4 = add i8 %t3, 3
  store i8 %t4, ptr %i
  br label %b1
b1:
  store i8 0, ptr %i
  %t6 = load i16, ptr %s0, align 1
  %t7 = zext i16 %t6 to i64
  %t8 = trunc i64 %t7 to i16
  %t5 = icmp slt i16 %t8, 2
  br i1 %t5, label %b4, label %b4
b2:
  store i8 0, ptr %i
  %t10 = load i8, ptr %i
  %t11 = load i8, ptr %m0
  %t9 = icmp ult i8 %t10, %t11
  br i1 %t9, label %b3, label %b4
b3:
  %t12 = load i8, ptr %i
  %t13 = load i8, ptr %i
  %t15 = load i8, ptr %i
  %t16 = load i8, ptr %m0
  %t14 = icmp eq i8 %t15, %t16
  br i1 %t14, label %b4, label %b3
b4:
  call void @use()
  call void @use()
  ret void
}
define void @f8(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i8 -2, ptr %i
  %m0 = alloca i64
  store i64 1, ptr %m0
  br label %b0
b0:
  %t5 = load i8, ptr %i
  %t6 = sext i8 %t5 to i64
  %t7 = add i64 %t6, 2
  %t8 = trunc i64 %t7 to i8
  store i8 %t8, ptr %i
  %t10 = sext i32 %b to i64
  %t11 = trunc i64 %t10 to i8
  %t12 = zext i8 %t11 to i16
  %t9 = icmp sge i16 %t12, 0
  br i1 %t9, label %b2, label %b3
b1:
  store i8 0, ptr %i
  br label %b4
b2:
  %t14 = load i8, ptr %i
  %t15 = load i64, ptr %m0
  %t16 = trunc i64 %t15 to i8
  %t13 = icmp uge i8 %t16, %t14
  br i1 %t13, label %b2, label %b4
b3:
  br label %b1
b4:
  ret void
}
define internal void @g9(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i64 127, ptr %i
  %m0 = alloca i16
  store i16 256, ptr %m0
  %m1 = alloca i8
  store i8 2, ptr %m1
  br label %b0
b0:
  store i64 0, ptr %i
  store i64 0, ptr %i
  %t5 = load i64, ptr %i
  %t6 = trunc i64 %t5 to i32
  %t7 = add i32 %t6, 2
  %t8 = zext i32 %t7 to i64
  store i64 %t8, ptr %i
  %t10 = trunc i32 %a to i16
  %t9 = icmp sle i16 %t10, 1
  br i1 %t9, label %b5, label %b3
b1:
  call void @use()
  call void @use()
  br label %b4
b2:
  store i64 1, ptr %i
  call void @use()
  %t17 = load i64, ptr %i
  %t18 = load i16, ptr %m0
  %t19 = zext i16 %t18 to i64
  %t16 = icmp eq i64 %t17, %t19
  br i1 %t16, label %b4, label %b5
b3:
  call void @use()
  %t11 = icmp sle i32 %a, 1
  br i1 %t11, label %b6, label %b6
b4:
  call void @use()
  %t20 = load i64, ptr %i
  %t21 = icmp sle i32 %a, 1
  br i1 %t21, label %b5, label %b5
b5:
  call void @use()
  %t13 = load i64, ptr %i
  %t14 = trunc i64 %t13 to i8
  %t15 = sext i8 %t14 to i16
  %t12 = icmp slt i16 %t15, 4
  br i1 %t12, label %b6, label %b6
b6:
  call void @use()
  call void @use()
  ret void
}
define void @f9(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 256
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 256
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i8 0, ptr %i
  %m0 = alloca i16
  store i16 2, ptr %m0
  %m1 = alloca i64
  store i64 256, ptr %m1
  br label %b0
b0:
  call void @use()
  %t6 = load i8, ptr %i
  %t7 = zext i8 %t6 to i32
  %t8 = add i32 %t7, 2
  %t9 = trunc i32 %t8 to i8
  store i8 %t9, ptr %i
  %t11 = load i8, ptr %i
  %t12 = sext i8 %t11 to i32
  %t10 = icmp eq i32 %t12, 1
  br i1 %t10, label %b5, label %b5
b1:
  store i8 2, ptr %i
  %t15 = call i32 @input()
  %t14 = icmp slt i32 %t15, 2
  br i1 %t14, label %b5, label %b5
b2:
  call void @use()
  %t17 = load i8, ptr %s0, align 1
  %t18 = zext i8 %t17 to i64
  %t16 = icmp ugt i64 %t18, 1
  br i1 %t16, label %b4, label %b4
b3:
  %t19 = load i8, ptr %i
  call void @use()
  %t21 = load i8, ptr %i
  %t22 = zext i8 %t21 to i64
  %t23 = trunc i64 %t22 to i8
  %t24 = sext i8 %t23 to i32
  %t20 = icmp ne i32 %t24, 255
  br i1 %t20, label %b5, label %b5
b4:
  %t26 = load i8, ptr %i
  %t25 = icmp uge i8 %t26, -2
  br i1 %t25, label %b5, label %b1
b5:
  call void @use()
  %t13 = load i8, ptr %i
  ret void
}
define void @f10(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  store i8 -2, ptr %i
  store i32 256, ptr %j
  %m0 = alloca i64
  store i64 3, ptr %m0
  %m1 = alloca i64
  store i64 2, ptr %m1
  br label %b0
b0:
  call void @use()
  %t3 = load i8, ptr %i
  %t4 = add i8 %t3, 3
  store i8 %t4, ptr %i
  %t5 = zext i8 %t4 to i16
  %t6 = load i64, ptr %m0
  %t7 = trunc i64 %t6 to i16
  %t2 = icmp ule i16 %t5, %t7
  br i1 %t2, label %b5, label %b5
b1:
  store i32 2, ptr %j
  ret void
b2:
  %t8 = load i8, ptr %i
  %t10 = load i32, ptr %s0, align 1
  %t11 = trunc i32 %t10 to i16
  %t12 = zext i16 %t11 to i64
  %t9 = icmp slt i64 %t12, 127
  br i1 %t9, label %b3, label %b4
b3:
  call void @use()
  %t13 = load i32, ptr %j
  %t14 = trunc i32 %t13 to i8
  %t15 = add i8 %t14, -1
  %t16 = sext i8 %t15 to i32
  store i32 %t16, ptr %j
  call void @use()
  %t18 = load i32, ptr %j
  %t19 = trunc i32 %t18 to i16
  %t17 = icmp eq i16 0, %t19
  br i1 %t17, label %b5, label %b4
b4:
  %t21 = trunc i32 %b to i8
  %t22 = zext i8 %t21 to i16
  %t23 = trunc i16 %t22 to i8
  %t20 = icmp sle i8 %t23, 3
  br i1 %t20, label %b5, label %b5
b5:
  call void @use()
  ret void
}
define void @f11(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i8 2, ptr %i
  %m0 = alloca i64
  store i64 3, ptr %m0
  %m1 = alloca i16
  store i16 256, ptr %m1
  br label %b0
b0:
  %t3 = load i8, ptr %i
  %t5 = load i8, ptr %i
  %t6 = sext i8 %t5 to i64
  %t7 = trunc i64 %t6 to i32
  %t8 = zext i32 %t7 to i64
  %t9 = load i16, ptr %m1
  %t10 = zext i16 %t9 to i64
  %t4 = icmp ne i64 %t8, %t10
  br i1 %t4, label %b5, label %b1
b1:
  ret void
b2:
  %t11 = load i8, ptr %i
  %t12 = add i8 %t11, 2
  store i8 %t12, ptr %i
  ret void
b3:
  br label %b4
b4:
  %t13 = load i8, ptr %i
  %t14 = sext i8 %t13 to i32
  %t15 = add i32 %t14, 255
  %t16 = trunc i32 %t15 to i8
  store i8 %t16, ptr %i
  %t18 = load i16, ptr %s0, align 1
  %t17 = icmp ugt i16 %t18, 3
  br i1 %t17, label %b5, label %b5
b5:
  store i8 2, ptr %i
  ret void
}
define internal void @g12(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %a, 127
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i32 0, ptr %i
  store i32 127, ptr %j
  %m0 = alloca i8
  store i8 -1, ptr %m0
  br label %b0
b0:
  %t8 = load i32, ptr %i
  %t9 = sext i32 %t8 to i64
  %t7 = icmp slt i64 %t9, 255
  br i1 %t7, label %b4, label %b3
b1:
  %t19 = load i32, ptr %i
  %t20 = add i32 %t19, 1
  store i32 %t20, ptr %i
  %t18 = icmp sgt i32 %t20, 2
  br i1 %t18, label %b2, label %b3
b2:
  call void @use()
  %t16 = load i32, ptr %j
  %t17 = sext i32 %t16 to i64
  %t15 = icmp sge i64 -1, %t17
  br i1 %t15, label %b4, label %b2
b3:
  call void @use()
  %t11 = load i32, ptr %j
  %t12 = zext i32 %t11 to i64
  %t10 = icmp sgt i64 %t12, 2
  br i1 %t10, label %b2, label %b4
b4:
  call void @use()
  %t13 = load i32, ptr %j
  %t14 = add i32 %t13, 3
  store i32 %t14, ptr %j
  ret void
}
define void @f12(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 1
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %b, 1
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i32 0, ptr %i
  store i8 -1, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i16
  store i16 2, ptr %m1
  br label %b0
b0:
  call void @g12(i32 %b, i32 3)
  call void @g12(i32 1, i32 %a)
  call void @use()
  %t7 = zext i32 %a to i64
  %t8 = trunc i64 %t7 to i16
  %t6 = icmp sgt i16 %t8, 1
  br i1 %t6, label %b2, label %b1
b1:
  %t9 = load i32, ptr %k
  %t10 = sext i32 %t9 to i64
  %t11 = add i64 %t10, 256
  %t12 = trunc i64 %t11 to i32
  store i32 %t12, ptr %k
  br label %b1
b2:
  call void @g12(i32 0, i32 1)
  ret void
}
define void @f13(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 -1, ptr %i
  %m0 = alloca i8
  store i8 3, ptr %m0
  br label %b0
b0:
  %t4 = load i32, ptr %i
  %t5 = add i32 %t4, 1
  store i32 %t5, ptr %i
  %t3 = icmp ult i32 %t5, 255
  br i1 %t3, label %b1, label %b4
b1:
  %t7 = load i32, ptr %i
  %t6 = icmp sgt i32 0, %t7
  br i1 %t6, label %b2, label %b3
b2:
  ret void
b3:
  call void @use()
  %t9 = load i32, ptr %i
  %t10 = load i8, ptr %m0
  %t11 = sext i8 %t10 to i32
  %t8 = icmp sgt i32 %t9, %t11
  br i1 %t8, label %b3, label %b4
b4:
  call void @use()
  ret void
}
define internal void @g14(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i64 256, ptr %i
  store i8 0, ptr %j
  store i32 -1, ptr %k
  %m0 = alloca i64
  store i64 3, ptr %m0
  br label %b0
b0:
  %t6 = load i16, ptr %s0, align 1
  %t7 = trunc i16 %t6 to i8
  %t5 = icmp uge i8 %t7, 0
  br i1 %t5, label %b2, label %b4
b1:
  call void @use()
  call void @use()
  call void @use()
  %t23 = load i8, ptr %j
  %t24 = sext i8 %t23 to i16
  %t22 = icmp ult i16 %t24, 0
  br i1 %t22, label %b2, label %b3
b2:
  %t8 = load i64, ptr %i
  %t10 = load i32, ptr %k
  %t11 = load i64, ptr %m0
  %t12 = trunc i64 %t11 to i32
  %t9 = icmp sle i32 %t12, %t10
  br i1 %t9, label %b3, label %b4
b3:
  %t13 = load i64, ptr %i
  %t14 = add i64 %t13, 3
  store i64 %t14, ptr %i
  %t15 = load i32, ptr %k
  %t16 = trunc i32 %t15 to i8
  %t17 = add i8 %t16, 1
  %t18 = zext i8 %t17 to i32
  store i32 %t18, ptr %k
  %t20 = load i64, ptr %i
  %t21 = trunc i64 %t20 to i16
  %t19 = icmp sge i16 %t21, 2
  br i1 %t19, label %b1, label %b2
b4:
  call void @use()
  call void @use()
  ret void
}
define void @f14(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i32 255, ptr %i
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i8
  store i8 -1, ptr %m1
  br label %b0
b0:
  %t5 = load i32, ptr %i
  %t6 = add i32 %t5, 256
  store i32 %t6, ptr %i
  call void @use()
  %t8 = load i32, ptr %i
  %t7 = icmp slt i32 %t8, 2
  br i1 %t7, label %b3, label %b2
b1:
  call void @use()
  call void @g14(i32 %a, i32 %b)
  br label %b4
b2:
  %t10 = load i32, ptr %i
  %t11 = trunc i32 %t10 to i16
  %t9 = icmp ult i16 %t11, 3
  br i1 %t9, label %b3, label %b3
b3:
  %t13 = load i32, ptr %i
  %t14 = trunc i32 %t13 to i8
  %t15 = sext i8 %t14 to i16
  %t16 = sext i16 %t15 to i64
  %t17 = load i64, ptr %m0
  %t12 = icmp sge i64 %t16, %t17
  br i1 %t12, label %b1, label %b4
b4:
  call void @use()
  ret void
}
define void @f15(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 256
  store i32 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %b, 127
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i32 256, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  store i32 0, ptr %i
  %t7 = load i32, ptr %a.addr, align 1
  %t6 = icmp eq i32 %t7, 3
  br i1 %t6, label %b6, label %b5
b1:
  store i32 0, ptr %i
  %t19 = load i32, ptr %j
  %t20 = trunc i32 %t19 to i8
  %t21 = sext i8 %t20 to i16
  %t22 = load i8, ptr %m0
  %t23 = sext i8 %t22 to i16
  %t18 = icmp ult i16 %t21, %t23
  br i1 %t18, label %b6, label %b5
b2:
  %t25 = load i32, ptr %i
  %t26 = sext i32 %t25 to i64
  %t27 = trunc i64 %t26 to i32
  %t28 = load i8, ptr %m0
  %t29 = zext i8 %t28 to i32
  %t24 = icmp ne i32 %t27, %t29
  br i1 %t24, label %b3, label %b3
b3:
  %t12 = load i32, ptr %j
  %t13 = sext i32 %t12 to i64
  %t14 = add i64 %t13, 1
  %t15 = trunc i64 %t14 to i32
  store i32 %t15, ptr %j
  %t16 = trunc i32 %t15 to i16
  %t17 = sext i16 %t16 to i32
  %t11 = icmp sgt i32 1, %t17
  br i1 %t11, label %b3, label %b5
b4:
  ret void
b5:
  %t8 = load i32, ptr %i
  %t9 = add i32 %t8, 1
  store i32 %t9, ptr %i
  %t10 = load i32, ptr %i
  call void @use()
  br label %b3
b6:
  ret void
}
define void @f16(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i8 127, ptr %i
  store i64 2, ptr %j
  %m0 = alloca i32
  store i32 256, ptr %m0
  br label %b0
b0:
  store i8 0, ptr %i
  call void @use()
  %t3 = load i64, ptr %j
  %t5 = load i64, ptr %j
  %t6 = trunc i64 %t5 to i32
  %t7 = trunc i32 %t6 to i16
  %t8 = load i32, ptr %m0
  %t9 = trunc i32 %t8 to i16
  %t4 = icmp ugt i16 %t7, %t9
  br i1 %t4, label %b2, label %b1
b1:
  %t10 = load i64, ptr %j
  %t11 = add i64 %t10, 1
  store i64 %t11, ptr %j
  br label %b1
b2:
  ret void
}
define void @f17(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %a, 0
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i64 127, ptr %i
  store i32 256, ptr %j
  %m0 = alloca i64
  store i64 3, ptr %m0
  %m1 = alloca i16
  store i16 255, ptr %m1
  br label %b0
b0:
  %t7 = load i64, ptr %i
  %t8 = trunc i64 %t7 to i8
  %t9 = add i8 %t8, 2
  %t10 = sext i8 %t9 to i64
  store i64 %t10, ptr %i
  br label %b2
b1:
  %t12 = load i32, ptr %j
  %t13 = sext i32 %t12 to i64
  %t14 = add i64 %t13, 3
  %t15 = trunc i64 %t14 to i32
  store i32 %t15, ptr %j
  call void @use()
  br label %b2
b2:
  %t11 = load i32, ptr %j
  ret void
}
define void @f18(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i64
  %k = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 256
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 256
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i64 0, ptr %i
  store i64 0, ptr %j
  store i32 127, ptr %k
  %m0 = alloca i16
  store i16 3, ptr %m0
  br label %b0
b0:
  call void @use()
  %t7 = load i64, ptr %j
  %t8 = trunc i64 %t7 to i8
  %t9 = sext i8 %t8 to i16
  %t6 = icmp eq i16 %t9, 256
  br i1 %t6, label %b5, label %b2
b1:
  call void @use()
  %t23 = load i64, ptr %i
  %t22 = icmp sge i64 1, %t23
  br i1 %t22, label %b3, label %b4
b2:
  %t10 = load i64, ptr %i
  %t11 = add i64 %t10, 255
  store i64 %t11, ptr %i
  %t12 = load i64, ptr %j
  %t13 = trunc i64 %t12 to i32
  %t14 = add i32 %t13, 3
  %t15 = zext i32 %t14 to i64
  store i64 %t15, ptr %j
  %t16 = load i32, ptr %k
  %t17 = add i32 %t16, 1
  store i32 %t17, ptr %k
  %t19 = sext i32 %a to i64
  %t18 = icmp ule i64 %t19, 2
  br i1 %t18, label %b6, label %b6
b3:
  %t24 = load i64, ptr %i
  store i64 1, ptr %i
  %t26 = load i32, ptr %k
  %t27 = load i16, ptr %m0
  %t28 = zext i16 %t27 to i32
  %t25 = icmp ugt i32 %t28, %t26
  br i1 %t25, label %b3, label %b5
b4:
  call void @use()
  call void @use()
  %t30 = load i64, ptr %i
  %t31 = trunc i64 %t30 to i8
  %t32 = zext i8 %t31 to i32
  %t33 = load i16, ptr %m0
  %t34 = sext i16 %t33 to i32
  %t29 = icmp uge i32 %t34, %t32
  br i1 %t29, label %b2, label %b5
b5:
  br label %b5
b6:
  %t20 = load i64, ptr %j
  %t21 = add i64 %t20, 1
  store i64 %t21, ptr %j
  call void @use()
  ret void
}
define internal void @g19(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i8 -1, ptr %i
  %m0 = alloca i32
  store i32 256, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  call void @use()
  call void @use()
  %t5 = load i8, ptr %i
  %t6 = add i8 %t5, 1
  store i8 %t6, ptr %i
  %t8 = load i8, ptr %i
  %t9 = sext i8 %t8 to i16
  %t10 = sext i16 %t9 to i64
  %t7 = icmp uge i64 %t10, 254
  br i1 %t7, label %b1, label %b2
b1:
  call void @use()
  %t12 = trunc i32 %b to i16
  %t11 = icmp uge i16 %t12, 0
  br i1 %t11, label %b2, label %b2
b2:
  call void @use()
  call void @use()
  ret void
}
define void @f19(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %b, 1
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i32 -1, ptr %i
  %m0 = alloca i8
  store i8 3, ptr %m0
  %m1 = alloca i64
  store i64 2, ptr %m1
  br label %b0
b0:
  %t7 = load i32, ptr %i
  %t8 = sext i32 %t7 to i64
  %t9 = add i64 %t8, 255
  %t10 = trunc i64 %t9 to i32
  store i32 %t10, ptr %i
  call void @use()
  %t12 = load i32, ptr %i
  %t13 = load i64, ptr %m1
  %t14 = trunc i64 %t13 to i32
  %t11 = icmp sle i32 %t12, %t14
  br i1 %t11, label %b3, label %b6
b1:
  call void @use()
  %t19 = icmp ugt i32 %b, 255
  br i1 %t19, label %b2, label %b4
b2:
  call void @use()
  store i32 2, ptr %i
  call void @use()
  %t20 = icmp ugt i32 %b, 255
  br i1 %t20, label %b2, label %b5
b3:
  %t15 = load i32, ptr %i
  %t16 = icmp ugt i32 %b, 255
  br i1 %t16, label %b4, label %b4
b4:
  %t18 = call i32 @input()
  %t17 = icmp slt i32 %t18, 2
  br i1 %t17, label %b6, label %b6
b5:
  call void @g19(i32 0, i32 3)
  call void @use()
  %t22 = load i32, ptr %i
  %t23 = sext i32 %t22 to i64
  %t24 = trunc i64 %t23 to i32
  %t25 = load i8, ptr %m0
  %t26 = zext i8 %t25 to i32
  %t21 = icmp sgt i32 %t26, %t24
  br i1 %t21, label %b6, label %b3
b6:
  store i32 0, ptr %i
  ret void
}
define internal void @g20(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 0
  store i32 %t2, ptr %s1
  store i8 2, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  %t3 = icmp sgt i32 %b, 2
  br i1 %t3, label %b4, label %b1
b1:
  call void @use()
  %t5 = load i8, ptr %i
  %t6 = zext i8 %t5 to i32
  %t7 = add i32 %t6, 1
  %t8 = trunc i32 %t7 to i8
  store i8 %t8, ptr %i
  %t4 = icmp slt i8 %t8, 2
  br i1 %t4, label %b2, label %b4
b2:
  call void @use()
  %t9 = load i8, ptr %i
  %t10 = zext i8 %t9 to i64
  %t11 = add i64 %t10, 256
  %t12 = trunc i64 %t11 to i8
  store i8 %t12, ptr %i
  %t14 = load i8, ptr %j
  %t15 = sext i8 %t14 to i32
  %t16 = zext i32 %t15 to i64
  %t17 = trunc i64 %t16 to i32
  %t13 = icmp ult i32 2, %t17
  br i1 %t13, label %b4, label %b3
b3:
  ret void
b4:
  call void @use()
  ret void
}
define void @f20(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i8 1, ptr %i
  store i16 254, ptr %j
  %m0 = alloca i32
  store i32 255, ptr %m0
  br label %b0
b0:
  call void @g20(i32 0, i32 1)
  %t5 = load i16, ptr %j
  %t6 = add i16 %t5, 256
  store i16 %t6, ptr %j
  %t7 = icmp ne i32 %a, 255
  br i1 %t7, label %b3, label %b5
b1:
  %t12 = load i16, ptr %j
  %t13 = load i16, ptr %j
  %t15 = load i16, ptr %s0, align 1
  %t16 = sext i16 %t15 to i32
  %t17 = zext i32 %t16 to i64
  %t18 = trunc i64 %t17 to i8
  %t14 = icmp uge i8 %t18, 2
  br i1 %t14, label %b2, label %b2
b2:
  call void @use()
  br label %b5
b3:
  store i8 0, ptr %i
  call void @use()
  call void @g20(i32 3, i32 1)
  %t9 = trunc i32 %b to i8
  %t8 = icmp uge i8 %t9, -1
  br i1 %t8, label %b6, label %b5
b4:
  store i16 1, ptr %j
  %t20 = load i8, ptr %i
  %t19 = icmp uge i8 %t20, 0
  br i1 %t19, label %b6, label %b5
b5:
  %t11 = load i8, ptr %i
  %t10 = icmp eq i8 %t11, -1
  br i1 %t10, label %b2, label %b6
b6:
  ret void
}
define internal void @g21(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %k = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  store i64 0, ptr %i
  store i32 0, ptr %j
  store i16 127, ptr %k
  %m0 = alloca i8
  store i8 0, ptr %m0
  br label %b0
b0:
  %t2 = load i32, ptr %j
  %t3 = add i32 %t2, 3
  store i32 %t3, ptr %j
  br label %b3
b1:
  call void @use()
  br label %b3
b2:
  %t6 = load i64, ptr %i
  %t7 = add i64 %t6, 1
  store i64 %t7, ptr %i
  call void @use()
  br label %b1
b3:
  %t4 = load i16, ptr %k
  %t5 = add i16 %t4, 3
  store i16 %t5, ptr %k
  ret void
}
define void @f21(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %b, 256
  store i32 %t5, ptr %s2
  store i8 0, ptr %i
  %m0 = alloca i32
  store i32 255, ptr %m0
  br label %b0
b0:
  %t6 = load i8, ptr %i
  %t7 = add i8 %t6, 3
  store i8 %t7, ptr %i
  %t8 = load i8, ptr %i
  br label %b1
b1:
  store i8 2, ptr %i
  %t10 = load i8, ptr %s1, align 1
  %t9 = icmp ugt i8 %t10, -1
  br i1 %t9, label %b4, label %b2
b2:
  br label %b2
b3:
  call void @use()
  %t12 = load i8, ptr %i
  %t13 = zext i8 %t12 to i32
  %t14 = trunc i32 %t13 to i16
  %t15 = sext i16 %t14 to i64
  %t11 = icmp sgt i64 %t15, 256
  br i1 %t11, label %b3, label %b4
b4:
  call void @use()
  call void @g21(i32 %a, i32 %b)
  ret void
}
define internal void @g22(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 255
  store i32 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %b, 0
  store i32 %t4, ptr %s2
  store i32 2, ptr %i
  %m0 = alloca i8
  store i8 3, ptr %m0
  br label %b0
b0:
  %t6 = load i32, ptr %i
  %t5 = icmp ult i32 4, %t6
  br i1 %t5, label %b4, label %b2
b1:
  ret void
b2:
  br label %b5
b3:
  call void @use()
  %t20 = load i32, ptr %i
  %t21 = sext i32 %t20 to i64
  %t22 = load i8, ptr %m0
  %t23 = zext i8 %t22 to i64
  %t19 = icmp ugt i64 %t23, %t21
  br i1 %t19, label %b6, label %b4
b4:
  %t7 = load i32, ptr %i
  %t8 = trunc i32 %t7 to i8
  %t9 = add i8 %t8, 2
  %t10 = sext i8 %t9 to i32
  store i32 %t10, ptr %i
  %t12 = load i32, ptr %i
  %t11 = icmp ule i32 %t12, 256
  br i1 %t11, label %b5, label %b3
b5:
  %t13 = load i32, ptr %i
  store i32 1, ptr %i
  %t15 = load i32, ptr %i
  %t16 = load i8, ptr %m0
  %t17 = sext i8 %t16 to i32
  %t14 = icmp sle i32 %t15, %t17
  br i1 %t14, label %b6, label %b6
b6:
  call void @use()
  %t18 = load i32, ptr %i
  ret void
}
define void @f22(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %a, 255
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i8 -1, ptr %i
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t8 = load i8, ptr %i
  %t9 = zext i8 %t8 to i32
  %t10 = sext i32 %t9 to i64
  %t7 = icmp ule i64 %t10, 0
  br i1 %t7, label %b4, label %b1
b1:
  br label %b3
b2:
  %t19 = load i32, ptr %a.addr, align 1
  %t18 = icmp eq i32 %t19, 256
  br i1 %t18, label %b2, label %b4
b3:
  call void @g22(i32 1, i32 %a)
  %t14 = load i8, ptr %i
  %t15 = sext i8 %t14 to i64
  %t16 = load i32, ptr %m0
  %t17 = zext i32 %t16 to i64
  %t13 = icmp uge i64 %t15, %t17
  br i1 %t13, label %b7, label %b6
b4:
  store i8 1, ptr %i
  br label %b5
b5:
  store i8 2, ptr %i
  call void @use()
  call void @g22(i32 1, i32 3)
  br label %b7
b6:
  br label %b3
b7:
  %t11 = load i8, ptr %i
  %t12 = add i8 %t11, 2
  store i8 %t12, ptr %i
  ret void
}
define internal void @g23(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %k = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 1
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i8 -1, ptr %i
  store i32 0, ptr %j
  store i64 0, ptr %k
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b1
b1:
  call void @use()
  call void @use()
  %t7 = load i32, ptr %j
  %t8 = add i32 %t7, 255
  store i32 %t8, ptr %j
  %t9 = icmp slt i32 %a, 1
  br i1 %t9, label %b1, label %b2
b2:
  call void @use()
  ret void
}
define void @f23(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i16 255, ptr %i
  store i64 2, ptr %j
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i64
  store i64 255, ptr %m1
  br label %b0
b0:
  call void @use()
  %t6 = sext i32 %a to i64
  %t5 = icmp sle i64 %t6, 1
  br i1 %t5, label %b1, label %b4
b1:
  %t8 = load i16, ptr %i
  %t7 = icmp ule i16 %t8, 1
  br i1 %t7, label %b4, label %b4
b2:
  %t13 = load i64, ptr %j
  %t15 = call i32 @input()
  %t14 = icmp slt i32 %t15, 3
  br i1 %t14, label %b3, label %b2
b3:
  call void @use()
  br label %b4
b4:
  %t9 = load i16, ptr %i
  %t10 = zext i16 %t9 to i64
  %t11 = add i64 %t10, 256
  %t12 = trunc i64 %t11 to i16
  store i16 %t12, ptr %i
  call void @g23(i32 255, i32 0)
  ret void
}
define internal void @g24(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 0
  store i32 %t3, ptr %s1
  store i8 1, ptr %i
  store i32 -1, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i32
  store i32 255, ptr %m0
  %m1 = alloca i16
  store i16 2, ptr %m1
  br label %b0
b0:
  %t4 = load i8, ptr %i
  %t5 = add i8 %t4, 3
  store i8 %t5, ptr %i
  call void @use()
  call void @use()
  br label %b1
b1:
  %t7 = load i8, ptr %s0, align 1
  %t6 = icmp ule i8 %t7, 0
  br i1 %t6, label %b2, label %b2
b2:
  ret void
}
define void @f24(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %b, 256
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i32 256, ptr %i
  store i32 0, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i8
  store i8 3, ptr %m0
  %m1 = alloca i64
  store i64 3, ptr %m1
  br label %b0
b0:
  %t7 = load i32, ptr %j
  %t8 = trunc i32 %t7 to i8
  %t9 = add i8 %t8, 1
  %t10 = zext i8 %t9 to i32
  store i32 %t10, ptr %j
  %t11 = load i32, ptr %i
  call void @g24(i32 1, i32 %a)
  %t13 = load i32, ptr %k
  %t12 = icmp sge i32 %t13, 1
  br i1 %t12, label %b4, label %b1
b1:
  %t14 = load i32, ptr %k
  %t15 = add i32 %t14, 256
  store i32 %t15, ptr %k
  call void @g24(i32 1, i32 3)
  %t17 = load i8, ptr %s0, align 1
  %t18 = zext i8 %t17 to i32
  %t19 = sext i32 %t18 to i64
  %t16 = icmp ule i64 %t19, 128
  br i1 %t16, label %b4, label %b2
b2:
  call void @g24(i32 255, i32 0)
  call void @use()
  br label %b4
b3:
  br label %b4
b4:
  call void @use()
  ret void
}
define void @f25(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %b, 255
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i32 -1, ptr %i
  store i16 127, ptr %j
  %m0 = alloca i64
  store i64 255, ptr %m0
  br label %b0
b0:
  %t7 = load i16, ptr %j
  %t8 = add i16 %t7, 256
  store i16 %t8, ptr %j
  %t10 = load i32, ptr %i
  %t11 = add i32 %t10, 1
  store i32 %t11, ptr %i
  %t12 = trunc i32 %t11 to i8
  %t13 = zext i8 %t12 to i64
  %t14 = trunc i64 %t13 to i32
  %t9 = icmp ult i32 %t14, 2
  br i1 %t9, label %b2, label %b5
b1:
  %t21 = load i16, ptr %j
  br label %b3
b2:
  %t16 = load i8, ptr %s0, align 1
  %t17 = sext i8 %t16 to i16
  %t15 = icmp eq i16 %t17, 1
  br i1 %t15, label %b4, label %b5
b3:
  call void @use()
  call void @use()
  %t23 = load i16, ptr %j
  %t22 = icmp uge i16 %t23, 257
  br i1 %t22, label %b5, label %b7
b4:
  call void @use()
  call void @use()
  call void @use()
  %t19 = load i32, ptr %a.addr, align 1
  %t20 = trunc i32 %t19 to i16
  %t18 = icmp ult i16 %t20, 255
  br i1 %t18, label %b5, label %b5
b5:
  call void @use()
  br label %b5
b6:
  call void @use()
  %t25 = load i32, ptr %i
  %t26 = sext i32 %t25 to i64
  %t24 = icmp eq i64 0, %t26
  br i1 %t24, label %b7, label %b5
b7:
  call void @use()
  ret void
}
define internal void @g26(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i8 1, ptr %i
  store i64 0, ptr %j
  %m0 = alloca i16
  store i16 256, ptr %m0
  br label %b0
b0:
  call void @use()
  br label %b4
b1:
  call void @use()
  ret void
b2:
  call void @use()
  call void @use()
  br label %b3
b3:
  store i64 1, ptr %j
  call void @use()
  %t7 = load i64, ptr %j
  %t8 = add i64 %t7, 256
  store i64 %t8, ptr %j
  %t10 = load i32, ptr %a.addr, align 1
  %t11 = trunc i32 %t10 to i16
  %t9 = icmp ugt i16 %t11, 1
  br i1 %t9, label %b4, label %b5
b4:
  call void @use()
  store i8 2, ptr %i
  %t5 = load i8, ptr %i
  %t6 = add i8 %t5, 1
  store i8 %t6, ptr %i
  br label %b2
b5:
  store i8 1, ptr %i
  call void @use()
  ret void
}
define void @f26(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 0, ptr %i
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  call void @g26(i32 2, i32 0)
  %t3 = load i32, ptr %i
  %t4 = trunc i32 %t3 to i8
  %t5 = add i8 %t4, -1
  %t6 = zext i8 %t5 to i32
  store i32 %t6, ptr %i
  br label %b2
b1:
  %t8 = load i32, ptr %a.addr, align 1
  %t9 = trunc i32 %t8 to i8
  %t10 = sext i8 %t9 to i16
  %t11 = zext i16 %t10 to i32
  %t7 = icmp ult i32 %t11, 0
  br i1 %t7, label %b1, label %b1
b2:
  store i32 2, ptr %i
  ret void
}
define internal void @g27(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i8 0, ptr %i
  %m0 = alloca i64
  store i64 256, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  call void @use()
  call void @use()
  %t6 = load i8, ptr %s1, align 1
  %t7 = zext i8 %t6 to i16
  %t8 = trunc i16 %t7 to i8
  %t9 = sext i8 %t8 to i16
  %t5 = icmp sge i16 %t9, 127
  br i1 %t5, label %b2, label %b1
b1:
  %t11 = load i8, ptr %s1, align 1
  %t12 = zext i8 %t11 to i16
  %t13 = trunc i16 %t12 to i8
  %t14 = sext i8 %t13 to i16
  %t10 = icmp sge i16 %t14, 127
  br i1 %t10, label %b6, label %b3
b2:
  %t16 = load i8, ptr %i
  %t17 = sext i8 %t16 to i32
  %t15 = icmp ule i32 1, %t17
  br i1 %t15, label %b5, label %b3
b3:
  %t18 = load i8, ptr %i
  %t19 = add i8 %t18, 3
  store i8 %t19, ptr %i
  ret void
b4:
  store i8 1, ptr %i
  call void @use()
  %t23 = load i32, ptr %a.addr, align 1
  %t24 = sext i32 %t23 to i64
  %t22 = icmp sgt i64 %t24, 255
  br i1 %t22, label %b6, label %b5
b5:
  call void @use()
  %t21 = load i8, ptr %i
  %t20 = icmp sge i8 -1, %t21
  br i1 %t20, label %b4, label %b6
b6:
  ret void
}
define void @f27(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 255
  store i32 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 256
  store i32 %t4, ptr %s2
  store i8 0, ptr %i
  %m0 = alloca i16
  store i16 1, ptr %m0
  br label %b0
b0:
  %t6 = load i8, ptr %i
  %t7 = zext i8 %t6 to i64
  %t5 = icmp sgt i64 %t7, 256
  br i1 %t5, label %b2, label %b1
b1:
  %t8 = load i8, ptr %i
  %t9 = zext i8 %t8 to i64
  %t10 = add i64 %t9, 1
  %t11 = trunc i64 %t10 to i8
  store i8 %t11, ptr %i
  %t13 = call i32 @input()
  %t12 = icmp slt i32 %t13, 3
  br i1 %t12, label %b2, label %b1
b2:
  call void @use()
  br label %b1
b3:
  ret void
}
define void @f28(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %a, 0
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i8 0, ptr %i
  store i64 255, ptr %j
  %m0 = alloca i32
  store i32 3, ptr %m0
  %m1 = alloca i64
  store i64 257, ptr %m1
  br label %b0
b0:
  call void @use()
  %t7 = load i64, ptr %j
  %t8 = add i64 %t7, 255
  store i64 %t8, ptr %j
  %t10 = load i8, ptr %i
  %t11 = zext i8 %t10 to i32
  %t12 = sext i32 %t11 to i64
  %t9 = icmp slt i64 %t12, 2
  br i1 %t9, label %b1, label %b1
b1:
  call void @use()
  %t13 = icmp ule i32 %b, 3
  br i1 %t13, label %b2, label %b1
b2:
  store i64 2, ptr %j
  %t15 = load i64, ptr %j
  %t16 = trunc i64 %t15 to i16
  %t17 = load i64, ptr %m1
  %t18 = trunc i64 %t17 to i16
  %t14 = icmp eq i16 %t18, %t16
  br i1 %t14, label %b3, label %b3
b3:
  store i64 0, ptr %j
  ret void
}
define void @f29(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i16 -1, ptr %i
  %m0 = alloca i8
  store i8 2, ptr %m0
  %m1 = alloca i64
  store i64 256, ptr %m1
  br label %b0
b0:
  %t3 = load i16, ptr %i
  %t4 = add i16 %t3, 2
  store i16 %t4, ptr %i
  %t6 = load i8, ptr %s0, align 1
  %t5 = icmp uge i8 %t6, -1
  br i1 %t5, label %b2, label %b6
b1:
  call void @use()
  %t13 = load i16, ptr %i
  %t14 = trunc i16 %t13 to i8
  %t15 = sext i8 %t14 to i32
  %t12 = icmp eq i32 %t15, 3
  br i1 %t12, label %b3, label %b7
b2:
  store i16 0, ptr %i
  br label %b7
b3:
  %t17 = load i16, ptr %i
  %t18 = load i64, ptr %m1
  %t19 = trunc i64 %t18 to i16
  %t16 = icmp eq i16 %t17, %t19
  br i1 %t16, label %b5, label %b6
b4:
  store i16 0, ptr %i
  %t21 = call i32 @input()
  %t20 = icmp slt i32 %t21, 3
  br i1 %t20, label %b6, label %b6
b5:
  %t22 = load i16, ptr %i
  %t24 = load i16, ptr %i
  %t25 = zext i16 %t24 to i32
  %t26 = load i8, ptr %m0
  %t27 = sext i8 %t26 to i32
  %t23 = icmp sgt i32 %t27, %t25
  br i1 %t23, label %b2, label %b3
b6:
  call void @use()
  %t8 = load i8, ptr %s0, align 1
  %t9 = sext i8 %t8 to i32
  %t10 = trunc i32 %t9 to i16
  %t11 = sext i16 %t10 to i32
  %t7 = icmp uge i32 %t11, 255
  br i1 %t7, label %b6, label %b7
b7:
  ret void
}
define void @f30(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 1
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i32 1, ptr %i
  %m0 = alloca i16
  store i16 256, ptr %m0
  %m1 = alloca i64
  store i64 2, ptr %m1
  br label %b0
b0:
  %t7 = load i32, ptr %i
  %t9 = call i32 @input()
  %t8 = icmp slt i32 %t9, 1
  br i1 %t8, label %b1, label %b3
b1:
  %t11 = load i32, ptr %i
  %t12 = sext i32 %t11 to i64
  %t13 = load i16, ptr %m0
  %t14 = sext i16 %t13 to i64
  %t10 = icmp uge i64 %t12, %t14
  br i1 %t10, label %b3, label %b2
b2:
  %t20 = load i32, ptr %i
  %t21 = zext i32 %t20 to i64
  %t22 = trunc i64 %t21 to i32
  %t23 = trunc i32 %t22 to i8
  %t19 = icmp ne i8 %t23, 2
  br i1 %t19, label %b3, label %b1
b3:
  %t15 = load i32, ptr %i
  %t16 = trunc i32 %t15 to i8
  %t17 = add i8 %t16, 3
  %t18 = zext i8 %t17 to i32
  store i32 %t18, ptr %i
  ret void
}
define void @f31(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 255
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i64 0, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  %t5 = call i32 @input()
  %t4 = icmp slt i32 %t5, 2
  br i1 %t4, label %b2, label %b2
b1:
  call void @use()
  br label %b3
b2:
  store i64 2, ptr %i
  %t6 = load i64, ptr %i
  %t7 = trunc i64 %t6 to i8
  %t8 = add i8 %t7, -1
  %t9 = sext i8 %t8 to i64
  store i64 %t9, ptr %i
  call void @use()
  %t11 = load i64, ptr %i
  %t12 = trunc i64 %t11 to i8
  %t10 = icmp eq i8 1, %t12
  br i1 %t10, label %b3, label %b3
b3:
  ret void
}
define void @f32(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 127
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %b, 255
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i64 1, ptr %i
  %m0 = alloca i16
  store i16 256, ptr %m0
  %m1 = alloca i8
  store i8 -1, ptr %m1
  br label %b0
b0:
  %t6 = load i64, ptr %i
  %t7 = trunc i64 %t6 to i32
  %t8 = add i32 %t7, 1
  %t9 = zext i32 %t8 to i64
  store i64 %t9, ptr %i
  %t11 = load i32, ptr %a.addr, align 1
  %t12 = trunc i32 %t11 to i16
  %t13 = trunc i16 %t12 to i8
  %t10 = icmp sge i8 %t13, 0
  br i1 %t10, label %b3, label %b3
b1:
  %t15 = load i64, ptr %i
  %t16 = trunc i64 %t15 to i16
  %t17 = sext i16 %t16 to i32
  %t18 = trunc i32 %t17 to i16
  %t14 = icmp uge i16 257, %t18
  br i1 %t14, label %b1, label %b2
b2:
  %t20 = call i32 @input()
  %t19 = icmp slt i32 %t20, 3
  br i1 %t19, label %b1, label %b3
b3:
  store i64 0, ptr %i
  ret void
}
define void @f33(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %b, 255
  store i32 %t4, ptr %s2
  store i32 -1, ptr %i
  store i8 127, ptr %j
  store i8 -2, ptr %k
  %m0 = alloca i64
  store i64 255, ptr %m0
  br label %b0
b0:
  %t5 = icmp ule i32 %a, 255
  br i1 %t5, label %b4, label %b7
b1:
  store i32 1, ptr %i
  br label %b3
b2:
  store i8 2, ptr %j
  call void @use()
  %t11 = load i32, ptr %s0, align 1
  %t10 = icmp ult i32 %t11, 3
  br i1 %t10, label %b7, label %b5
b3:
  %t12 = load i32, ptr %i
  %t13 = add i32 %t12, 1
  store i32 %t13, ptr %i
  call void @use()
  br label %b5
b4:
  br label %b7
b5:
  call void @use()
  call void @use()
  %t15 = load i32, ptr %i
  %t16 = trunc i32 %t15 to i16
  %t17 = trunc i16 %t16 to i8
  %t18 = sext i8 %t17 to i64
  %t14 = icmp ne i64 %t18, 0
  br i1 %t14, label %b6, label %b3
b6:
  br label %b7
b7:
  %t6 = load i8, ptr %k
  %t7 = sext i8 %t6 to i64
  %t8 = add i64 %t7, 256
  %t9 = trunc i64 %t8 to i8
  store i8 %t9, ptr %k
  ret void
}
define void @f34(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 256
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i32 127, ptr %i
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  call void @use()
  br label %b2
b1:
  call void @use()
  %t12 = trunc i32 %b to i8
  %t13 = zext i8 %t12 to i64
  %t11 = icmp eq i64 %t13, 127
  br i1 %t11, label %b1, label %b2
b2:
  store i32 2, ptr %i
  %t7 = load i32, ptr %i
  %t8 = trunc i32 %t7 to i8
  %t9 = add i8 %t8, 2
  %t10 = sext i8 %t9 to i32
  store i32 %t10, ptr %i
  ret void
}
define internal void @g35(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i64 0, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i64
  store i64 255, ptr %m0
  br label %b0
b0:
  %t3 = load i8, ptr %j
  %t4 = sext i8 %t3 to i64
  %t5 = add i64 %t4, 255
  %t6 = trunc i64 %t5 to i8
  store i8 %t6, ptr %j
  %t8 = load i8, ptr %j
  %t9 = sext i8 %t8 to i32
  %t7 = icmp slt i32 %t9, 1
  br i1 %t7, label %b3, label %b3
b1:
  %t15 = load i64, ptr %i
  %t16 = add i64 %t15, 256
  store i64 %t16, ptr %i
  call void @use()
  %t18 = load i16, ptr %s0, align 1
  %t19 = zext i16 %t18 to i32
  %t17 = icmp eq i32 %t19, 255
  br i1 %t17, label %b4, label %b2
b2:
  call void @use()
  call void @use()
  %t21 = load i64, ptr %i
  %t20 = icmp ugt i64 %t21, 255
  br i1 %t20, label %b3, label %b3
b3:
  store i8 1, ptr %j
  %t11 = load i8, ptr %j
  %t12 = zext i8 %t11 to i16
  %t13 = load i64, ptr %m0
  %t14 = trunc i64 %t13 to i16
  %t10 = icmp slt i16 %t12, %t14
  br i1 %t10, label %b1, label %b4
b4:
  store i8 1, ptr %j
  ret void
}
define void @f35(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 1
  store i32 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %b, 127
  store i32 %t4, ptr %s2
  store i64 127, ptr %i
  store i8 -1, ptr %j
  %m0 = alloca i64
  store i64 256, ptr %m0
  %m1 = alloca i64
  store i64 3, ptr %m1
  br label %b0
b0:
  %t5 = load i64, ptr %i
  %t6 = trunc i64 %t5 to i8
  %t7 = add i8 %t6, 1
  %t8 = sext i8 %t7 to i64
  store i64 %t8, ptr %i
  call void @use()
  br label %b5
b1:
  %t13 = load i64, ptr %i
  br label %b5
b2:
  %t14 = icmp eq i32 %b, 1
  br i1 %t14, label %b4, label %b5
b3:
  %t15 = load i8, ptr %j
  %t17 = load i32, ptr %s1, align 1
  %t18 = sext i32 %t17 to i64
  %t16 = icmp sge i64 %t18, 256
  br i1 %t16, label %b5, label %b4
b4:
  %t19 = icmp sle i32 %a, 128
  br i1 %t19, label %b3, label %b5
b5:
  %t9 = load i64, ptr %i
  %t10 = trunc i64 %t9 to i32
  %t11 = add i32 %t10, 255
  %t12 = sext i32 %t11 to i64
  store i64 %t12, ptr %i
  store i64 2, ptr %i
  store i64 0, ptr %i
  ret void
}
define void @f36(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 0
  store i32 %t2, ptr %s1
  %s2 = alloca i16
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s2
  store i8 0, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  %t5 = load i8, ptr %j
  %t6 = load i8, ptr %i
  br label %b1
b1:
  call void @use()
  call void @use()
  %t8 = load i8, ptr %i
  %t9 = sext i8 %t8 to i32
  %t10 = add i32 %t9, 3
  %t11 = trunc i32 %t10 to i8
  store i8 %t11, ptr %i
  %t7 = icmp uge i8 %t11, 4
  br i1 %t7, label %b2, label %b3
b2:
  %t12 = load i8, ptr %j
  %t13 = add i8 %t12, 2
  store i8 %t13, ptr %j
  %t15 = load i32, ptr %a.addr, align 1
  %t16 = trunc i32 %t15 to i16
  %t17 = sext i16 %t16 to i32
  %t18 = sext i32 %t17 to i64
  %t14 = icmp slt i64 %t18, 127
  br i1 %t14, label %b3, label %b1
b3:
  br label %b1
b4:
  ret void
}
define void @f37(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 255
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %b, 256
  store i32 %t4, ptr %s2
  store i32 254, ptr %i
  store i8 -2, ptr %j
  %m0 = alloca i64
  store i64 255, ptr %m0
  br label %b0
b0:
  br label %b2
b1:
  ret void
b2:
  %t6 = load i32, ptr %i
  %t7 = add i32 %t6, 255
  store i32 %t7, ptr %i
  %t5 = icmp sgt i32 %t7, 1
  br i1 %t5, label %b5, label %b7
b3:
  %t13 = load i32, ptr %i
  %t14 = trunc i32 %t13 to i8
  %t15 = sext i8 %t14 to i64
  %t12 = icmp sle i64 %t15, 1
  br i1 %t12, label %b7, label %b6
b4:
  br label %b6
b5:
  call void @use()
  br label %b5
b6:
  call void @use()
  %t17 = load i8, ptr %a.addr, align 1
  %t18 = zext i8 %t17 to i32
  %t16 = icmp sgt i32 %t18, 2
  br i1 %t16, label %b7, label %b7
b7:
  %t8 = load i8, ptr %j
  %t9 = zext i8 %t8 to i32
  %t10 = add i32 %t9, 3
  %t11 = trunc i32 %t10 to i8
  store i8 %t11, ptr %j
  call void @use()
  ret void
}
define void @f38(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 1, ptr %i
  store i16 -1, ptr %j
  %m0 = alloca i64
  store i64 1, ptr %m0
  br label %b0
b0:
  %t4 = load i8, ptr %s0, align 1
  %t5 = sext i8 %t4 to i32
  %t6 = trunc i32 %t5 to i16
  %t3 = icmp ule i16 %t6, 3
  br i1 %t3, label %b5, label %b1
b1:
  %t7 = load i16, ptr %j
  call void @use()
  br label %b3
b2:
  %t14 = load i32, ptr %i
  %t15 = add i32 %t14, 3
  store i32 %t15, ptr %i
  %t17 = trunc i32 %a to i8
  %t16 = icmp sle i8 %t17, 1
  br i1 %t16, label %b1, label %b4
b3:
  call void @use()
  %t11 = load i8, ptr %s0, align 1
  %t12 = sext i8 %t11 to i32
  %t13 = trunc i32 %t12 to i16
  %t10 = icmp ule i16 %t13, 3
  br i1 %t10, label %b5, label %b5
b4:
  call void @use()
  %t18 = load i32, ptr %i
  %t20 = load i32, ptr %i
  %t21 = trunc i32 %t20 to i8
  %t19 = icmp sge i8 3, %t21
  br i1 %t19, label %b5, label %b5
b5:
  %t8 = load i16, ptr %j
  %t9 = add i16 %t8, 2
  store i16 %t9, ptr %j
  ret void
}
define internal void @g39(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 0, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  %t3 = load i8, ptr %j
  %t4 = sext i8 %t3 to i32
  %t5 = add i32 %t4, 1
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %j
  call void @use()
  %t8 = load i32, ptr %i
  %t9 = trunc i32 %t8 to i8
  %t10 = zext i8 %t9 to i16
  %t7 = icmp ult i16 %t10, 256
  br i1 %t7, label %b2, label %b2
b1:
  %t19 = load i8, ptr %j
  %t20 = icmp slt i32 %b, 127
  br i1 %t20, label %b2, label %b2
b2:
  call void @use()
  %t11 = load i32, ptr %i
  %t13 = load i32, ptr %i
  %t14 = trunc i32 %t13 to i8
  %t15 = zext i8 %t14 to i32
  %t16 = trunc i32 %t15 to i16
  %t17 = load i8, ptr %m0
  %t18 = sext i8 %t17 to i16
  %t12 = icmp slt i16 %t16, %t18
  br i1 %t12, label %b2, label %b1
b3:
  %t21 = load i32, ptr %i
  %t22 = add i32 %t21, 256
  store i32 %t22, ptr %i
  call void @use()
  call void @use()
  ret void
}
define void @f39(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i8 0, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  %t5 = load i8, ptr %i
  %t6 = zext i8 %t5 to i32
  %t7 = add i32 %t6, 1
  %t8 = trunc i32 %t7 to i8
  store i8 %t8, ptr %i
  call void @use()
  %t10 = load i16, ptr %s0, align 1
  %t9 = icmp ugt i16 %t10, 255
  br i1 %t9, label %b5, label %b5
b1:
  call void @use()
  %t19 = load i16, ptr %s0, align 1
  %t18 = icmp ugt i16 %t19, 255
  br i1 %t18, label %b3, label %b6
b2:
  call void @use()
  call void @use()
  %t21 = load i8, ptr %i
  %t22 = sext i8 %t21 to i16
  %t20 = icmp slt i16 %t22, 3
  br i1 %t20, label %b3, label %b4
b3:
  call void @use()
  br label %b3
b4:
  %t11 = load i8, ptr %i
  %t13 = call i32 @input()
  %t12 = icmp slt i32 %t13, 3
  br i1 %t12, label %b6, label %b6
b5:
  call void @use()
  br label %b4
b6:
  call void @g39(i32 255, i32 %a)
  call void @g39(i32 %a, i32 3)
  %t14 = load i8, ptr %i
  %t15 = sext i8 %t14 to i64
  %t16 = add i64 %t15, 2
  %t17 = trunc i64 %t16 to i8
  store i8 %t17, ptr %i
  ret void
}
define void @f40(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 255, ptr %i
  %m0 = alloca i32
  store i32 1, ptr %m0
  %m1 = alloca i64
  store i64 2, ptr %m1
  br label %b0
b0:
  %t3 = load i32, ptr %i
  %t4 = zext i32 %t3 to i64
  %t5 = add i64 %t4, 1
  %t6 = trunc i64 %t5 to i32
  store i32 %t6, ptr %i
  %t8 = load i32, ptr %i
  %t9 = zext i32 %t8 to i64
  %t10 = trunc i64 %t9 to i16
  %t11 = load i32, ptr %m0
  %t12 = trunc i32 %t11 to i16
  %t7 = icmp sle i16 %t12, %t10
  br i1 %t7, label %b4, label %b2
b1:
  %t19 = load i32, ptr %i
  %t20 = add i32 %t19, 256
  store i32 %t20, ptr %i
  br label %b5
b2:
  %t14 = call i32 @input()
  %t13 = icmp slt i32 %t14, 1
  br i1 %t13, label %b4, label %b5
b3:
  call void @use()
  call void @use()
  %t22 = load i32, ptr %i
  %t21 = icmp sgt i32 %t22, 4
  br i1 %t21, label %b5, label %b5
b4:
  call void @use()
  %t16 = load i32, ptr %a.addr, align 1
  %t17 = trunc i32 %t16 to i8
  %t15 = icmp uge i8 %t17, 127
  br i1 %t15, label %b5, label %b2
b5:
  %t18 = load i32, ptr %i
  call void @use()
  ret void
}
define internal void @g41(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 2, ptr %i
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  call void @use()
  call void @use()
  %t3 = load i32, ptr %i
  %t4 = add i32 %t3, 255
  store i32 %t4, ptr %i
  %t6 = load i32, ptr %i
  %t7 = trunc i32 %t6 to i16
  %t8 = load i32, ptr %m0
  %t9 = trunc i32 %t8 to i16
  %t5 = icmp slt i16 %t7, %t9
  br i1 %t5, label %b1, label %b2
b1:
  store i32 1, ptr %i
  %t10 = icmp uge i32 %a, 255
  br i1 %t10, label %b2, label %b3
b2:
  %t12 = load i32, ptr %i
  %t13 = trunc i32 %t12 to i8
  %t14 = zext i8 %t13 to i16
  %t15 = load i32, ptr %m0
  %t16 = trunc i32 %t15 to i16
  %t11 = icmp ne i16 %t14, %t16
  br i1 %t11, label %b1, label %b3
b3:
  %t18 = load i32, ptr %i
  %t19 = trunc i32 %t18 to i8
  %t20 = load i32, ptr %m0
  %t21 = trunc i32 %t20 to i8
  %t17 = icmp uge i8 %t21, %t19
  br i1 %t17, label %b1, label %b2
b4:
  %t23 = sext i32 %a to i64
  %t22 = icmp uge i64 %t23, 255
  br i1 %t22, label %b5, label %b5
b5:
  call void @use()
  ret void
}
define void @f41(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i64 254, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i8
  store i8 0, ptr %m1
  br label %b0
b0:
  %t5 = load i64, ptr %i
  %t6 = trunc i64 %t5 to i8
  %t7 = add i8 %t6, 2
  %t8 = zext i8 %t7 to i64
  store i64 %t8, ptr %i
  br label %b3
b1:
  %t10 = load i64, ptr %i
  %t11 = trunc i64 %t10 to i32
  %t12 = load i64, ptr %m0
  %t13 = trunc i64 %t12 to i32
  %t9 = icmp ugt i32 %t13, %t11
  br i1 %t9, label %b2, label %b4
b2:
  store i8 0, ptr %j
  call void @use()
  %t14 = load i8, ptr %j
  %t15 = add i8 %t14, 0
  store i8 %t15, ptr %j
  %t17 = load i16, ptr %s1, align 1
  %t18 = trunc i16 %t17 to i8
  %t19 = zext i8 %t18 to i64
  %t20 = trunc i64 %t19 to i32
  %t16 = icmp uge i32 %t20, 1
  br i1 %t16, label %b4, label %b3
b3:
  ret void
b4:
  ret void
}
define void @f42(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 0
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 256
  store i32 %t4, ptr %s2
  store i8 -1, ptr %i
  store i8 1, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  call void @use()
  %t5 = load i8, ptr %i
  %t6 = add i8 %t5, 1
  store i8 %t6, ptr %i
  %t7 = load i8, ptr %i
  %t8 = icmp sge i32 %a, 3
  br i1 %t8, label %b1, label %b2
b1:
  call void @use()
  call void @use()
  %t10 = load i8, ptr %i
  %t11 = sext i8 %t10 to i16
  %t12 = trunc i16 %t11 to i8
  %t13 = load i8, ptr %m0
  %t9 = icmp ult i8 %t12, %t13
  br i1 %t9, label %b1, label %b3
b2:
  call void @use()
  call void @use()
  br label %b3
b3:
  %t14 = load i8, ptr %j
  %t15 = zext i8 %t14 to i64
  %t16 = add i64 %t15, 255
  %t17 = trunc i64 %t16 to i8
  store i8 %t17, ptr %j
  ret void
b4:
  store i8 2, ptr %j
  ret void
}
define void @f43(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 0
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %b, 256
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i64 127, ptr %i
  store i32 2, ptr %j
  store i32 2, ptr %k
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  call void @use()
  %t7 = load i32, ptr %k
  %t8 = add i32 %t7, 3
  store i32 %t8, ptr %k
  %t6 = icmp ne i32 %t8, 257
  br i1 %t6, label %b3, label %b3
b1:
  %t18 = load i32, ptr %j
  %t19 = add i32 %t18, 1
  store i32 %t19, ptr %j
  call void @use()
  %t20 = icmp sge i32 %a, 2
  br i1 %t20, label %b3, label %b6
b2:
  %t14 = load i64, ptr %i
  %t15 = trunc i64 %t14 to i16
  %t16 = trunc i16 %t15 to i8
  %t17 = sext i8 %t16 to i32
  %t13 = icmp slt i32 2, %t17
  br i1 %t13, label %b2, label %b5
b3:
  %t9 = load i64, ptr %i
  %t10 = add i64 %t9, 3
  store i64 %t10, ptr %i
  call void @use()
  br label %b5
b4:
  call void @use()
  call void @use()
  %t22 = load i32, ptr %j
  %t23 = load i8, ptr %m0
  %t24 = sext i8 %t23 to i32
  %t21 = icmp eq i32 %t24, %t22
  br i1 %t21, label %b5, label %b5
b5:
  %t12 = call i32 @input()
  %t11 = icmp slt i32 %t12, 3
  br i1 %t11, label %b3, label %b2
b6:
  ret void
}
define void @f44(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 255
  store i32 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 1
  store i32 %t4, ptr %s2
  store i8 -2, ptr %i
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i16
  store i16 256, ptr %m1
  br label %b0
b0:
  %t5 = load i8, ptr %i
  %t6 = add i8 %t5, -1
  store i8 %t6, ptr %i
  %t8 = load i8, ptr %i
  %t9 = sext i8 %t8 to i32
  %t10 = trunc i32 %t9 to i16
  %t7 = icmp slt i16 2, %t10
  br i1 %t7, label %b3, label %b1
b1:
  %t12 = call i32 @input()
  %t11 = icmp slt i32 %t12, 2
  br i1 %t11, label %b3, label %b3
b2:
  call void @use()
  call void @use()
  %t15 = call i32 @input()
  %t14 = icmp slt i32 %t15, 1
  br i1 %t14, label %b3, label %b3
b3:
  %t13 = load i8, ptr %i
  call void @use()
  ret void
}
define internal void @g45(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 254, ptr %i
  %m0 = alloca i64
  store i64 255, ptr %m0
  %m1 = alloca i64
  store i64 3, ptr %m1
  br label %b0
b0:
  call void @use()
  %t4 = trunc i32 %b to i8
  %t5 = sext i8 %t4 to i64
  %t3 = icmp eq i64 %t5, 0
  br i1 %t3, label %b2, label %b1
b1:
  %t7 = load i32, ptr %i
  %t8 = add i32 %t7, 255
  store i32 %t8, ptr %i
  %t9 = trunc i32 %t8 to i8
  %t6 = icmp sgt i8 %t9, 2
  br i1 %t6, label %b1, label %b2
b2:
  ret void
}
define void @f45(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 256
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 0
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i8 2, ptr %i
  store i8 -1, ptr %j
  store i64 256, ptr %k
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i8
  store i8 2, ptr %m1
  br label %b0
b0:
  %t6 = load i8, ptr %j
  %t7 = sext i8 %t6 to i64
  %t8 = add i64 %t7, 3
  %t9 = trunc i64 %t8 to i8
  store i8 %t9, ptr %j
  %t11 = load i8, ptr %j
  %t12 = zext i8 %t11 to i16
  %t10 = icmp uge i16 2, %t12
  br i1 %t10, label %b3, label %b1
b1:
  br label %b3
b2:
  %t14 = load i8, ptr %a.addr, align 1
  %t15 = sext i8 %t14 to i32
  %t16 = trunc i32 %t15 to i16
  %t17 = trunc i16 %t16 to i8
  %t13 = icmp sle i8 %t17, 0
  br i1 %t13, label %b2, label %b4
b3:
  call void @use()
  br label %b1
b4:
  %t18 = load i64, ptr %k
  %t19 = load i8, ptr %i
  %t20 = add i8 %t19, -1
  store i8 %t20, ptr %i
  %t21 = load i8, ptr %i
  %t22 = add i8 %t21, -1
  store i8 %t22, ptr %i
  ret void
}
define internal void @g46(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i32 255, ptr %i
  %m0 = alloca i16
  store i16 1, ptr %m0
  br label %b0
b0:
  call void @use()
  %t5 = load i32, ptr %i
  %t6 = add i32 %t5, 3
  store i32 %t6, ptr %i
  br label %b1
b1:
  %t7 = load i32, ptr %i
  %t9 = call i32 @input()
  %t8 = icmp slt i32 %t9, 1
  br i1 %t8, label %b2, label %b2
b2:
  %t10 = load i32, ptr %i
  %t12 = load i32, ptr %a.addr, align 1
  %t11 = icmp ule i32 %t12, 1
  br i1 %t11, label %b3, label %b1
b3:
  call void @use()
  ret void
b4:
  call void @use()
  br label %b3
b5:
  store i32 0, ptr %i
  ret void
}
define void @f46(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 255
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 255
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i32 255, ptr %i
  %m0 = alloca i32
  store i32 3, ptr %m0
  %m1 = alloca i64
  store i64 256, ptr %m1
  br label %b0
b0:
  %t7 = load i32, ptr %i
  %t8 = trunc i32 %t7 to i8
  %t9 = add i8 %t8, 1
  %t10 = sext i8 %t9 to i32
  store i32 %t10, ptr %i
  %t11 = zext i8 %t9 to i16
  %t12 = zext i16 %t11 to i64
  %t13 = trunc i64 %t12 to i32
  %t6 = icmp sgt i32 3, %t13
  br i1 %t6, label %b2, label %b3
b1:
  call void @use()
  %t15 = load i32, ptr %i
  %t16 = trunc i32 %t15 to i16
  %t17 = sext i16 %t16 to i64
  %t14 = icmp ne i64 255, %t17
  br i1 %t14, label %b2, label %b3
b2:
  call void @g46(i32 %a, i32 1)
  call void @use()
  store i32 2, ptr %i
  br label %b2
b3:
  call void @use()
  ret void
}
define internal void @g47(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 127
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 127
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i8 0, ptr %i
  store i64 254, ptr %j
  %m0 = alloca i64
  store i64 256, ptr %m0
  %m1 = alloca i16
  store i16 2, ptr %m1
  br label %b0
b0:
  call void @use()
  store i64 0, ptr %j
  br label %b3
b1:
  call void @use()
  call void @use()
  %t13 = load i64, ptr %j
  %t12 = icmp sge i64 256, %t13
  br i1 %t12, label %b2, label %b3
b2:
  call void @use()
  br label %b2
b3:
  %t6 = load i64, ptr %j
  %t7 = add i64 %t6, 1
  store i64 %t7, ptr %j
  %t8 = load i8, ptr %i
  %t9 = zext i8 %t8 to i64
  %t10 = add i64 %t9, 1
  %t11 = trunc i64 %t10 to i8
  store i8 %t11, ptr %i
  ret void
}
define void @f47(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 1
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i16 0, ptr %i
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  call void @g47(i32 3, i32 %a)
  %t6 = load i16, ptr %i
  call void @use()
  br label %b3
b1:
  %t19 = load i16, ptr %i
  %t20 = sext i16 %t19 to i64
  %t21 = trunc i64 %t20 to i8
  %t22 = load i32, ptr %m1
  %t23 = trunc i32 %t22 to i8
  %t18 = icmp eq i8 %t23, %t21
  br i1 %t18, label %b4, label %b2
b2:
  %t24 = load i16, ptr %i
  %t25 = load i16, ptr %i
  br label %b3
b3:
  %t7 = load i16, ptr %i
  %t8 = zext i16 %t7 to i64
  %t9 = add i64 %t8, 256
  %t10 = trunc i64 %t9 to i16
  store i16 %t10, ptr %i
  %t12 = load i16, ptr %i
  %t11 = icmp ult i16 %t12, 254
  br i1 %t11, label %b4, label %b5
b4:
  store i16 2, ptr %i
  %t14 = load i16, ptr %i
  %t15 = sext i16 %t14 to i64
  %t13 = icmp uge i64 %t15, 3
  br i1 %t13, label %b4, label %b5
b5:
  %t16 = load i16, ptr %i
  %t17 = load i16, ptr %i
  ret void
}
define void @f48(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 0
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 1
  store i32 %t4, ptr %s2
  store i32 255, ptr %i
  %m0 = alloca i16
  store i16 1, ptr %m0
  br label %b0
b0:
  call void @use()
  %t5 = load i32, ptr %i
  %t6 = sext i32 %t5 to i64
  %t7 = add i64 %t6, 255
  %t8 = trunc i64 %t7 to i32
  store i32 %t8, ptr %i
  call void @use()
  br label %b2
b1:
  %t12 = load i32, ptr %i
  br label %b2
b2:
  %t10 = call i32 @input()
  %t9 = icmp slt i32 %t10, 1
  br i1 %t9, label %b3, label %b4
b3:
  ret void
b4:
  %t11 = load i32, ptr %i
  ret void
}
define internal void @g49(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %a, 255
  store i32 %t5, ptr %s2
  store i64 127, ptr %i
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  %t7 = trunc i32 %a to i16
  %t8 = trunc i16 %t7 to i8
  %t6 = icmp eq i8 %t8, 1
  br i1 %t6, label %b2, label %b2
b1:
  store i64 1, ptr %i
  br label %b2
b2:
  call void @use()
  call void @use()
  %t9 = load i64, ptr %i
  %t10 = add i64 %t9, 2
  store i64 %t10, ptr %i
  %t12 = trunc i32 %a to i16
  %t13 = zext i16 %t12 to i32
  %t14 = zext i32 %t13 to i64
  %t11 = icmp eq i64 %t14, 1
  br i1 %t11, label %b3, label %b3
b3:
  call void @use()
  br label %b4
b4:
  store i64 2, ptr %i
  ret void
}
define void @f49(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i64 0, ptr %i
  %m0 = alloca i32
  store i32 257, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  call void @use()
  %t4 = load i8, ptr %s0, align 1
  %t3 = icmp uge i8 %t4, 3
  br i1 %t3, label %b1, label %b5
b1:
  ret void
b2:
  call void @use()
  br label %b3
b3:
  call void @use()
  %t10 = load i64, ptr %i
  %t11 = trunc i64 %t10 to i8
  %t12 = sext i8 %t11 to i16
  %t9 = icmp ult i16 2, %t12
  br i1 %t9, label %b1, label %b4
b4:
  %t13 = load i64, ptr %i
  %t14 = trunc i64 %t13 to i8
  %t15 = add i8 %t14, 1
  %t16 = zext i8 %t15 to i64
  store i64 %t16, ptr %i
  %t18 = load i64, ptr %i
  %t19 = load i8, ptr %m1
  %t20 = sext i8 %t19 to i64
  %t17 = icmp uge i64 %t20, %t18
  br i1 %t17, label %b5, label %b5
b5:
  %t5 = load i64, ptr %i
  %t6 = trunc i64 %t5 to i8
  %t7 = add i8 %t6, -1
  %t8 = sext i8 %t7 to i64
  store i64 %t8, ptr %i
  ret void
}
define void @f50(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i16 1, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i16
  store i16 1, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  store i16 0, ptr %i
  call void @use()
  store i32 0, ptr %j
  br label %b2
b1:
  br label %b2
b2:
  call void @use()
  %t5 = load i32, ptr %j
  %t6 = add i32 %t5, 255
  store i32 %t6, ptr %j
  br label %b4
b3:
  %t7 = load i16, ptr %i
  %t8 = zext i16 %t7 to i64
  %t9 = add i64 %t8, 255
  %t10 = trunc i64 %t9 to i16
  store i16 %t10, ptr %i
  br label %b2
b4:
  ret void
}
define void @f51(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 1
  store i32 %t2, ptr %s1
  store i8 0, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i16
  store i16 3, ptr %m1
  br label %b0
b0:
  call void @use()
  %t3 = load i8, ptr %j
  %t4 = add i8 %t3, 1
  store i8 %t4, ptr %j
  br label %b1
b1:
  call void @use()
  %t5 = load i8, ptr %i
  %t6 = add i8 %t5, 1
  store i8 %t6, ptr %i
  %t8 = trunc i32 %a to i16
  %t9 = sext i16 %t8 to i64
  %t7 = icmp uge i64 %t9, 0
  br i1 %t7, label %b3, label %b3
b2:
  call void @use()
  %t19 = load i8, ptr %j
  %t18 = icmp slt i8 2, %t19
  br i1 %t18, label %b4, label %b4
b3:
  %t11 = load i8, ptr %j
  %t10 = icmp sge i8 %t11, -1
  br i1 %t10, label %b3, label %b5
b4:
  call void @use()
  %t21 = load i8, ptr %i
  %t22 = zext i8 %t21 to i16
  %t23 = load i16, ptr %m1
  %t20 = icmp sle i16 %t22, %t23
  br i1 %t20, label %b6, label %b6
b5:
  call void @use()
  %t12 = load i8, ptr %j
  %t14 = load i8, ptr %i
  %t15 = sext i8 %t14 to i64
  %t16 = load i16, ptr %m1
  %t17 = zext i16 %t16 to i64
  %t13 = icmp sle i64 %t15, %t17
  br i1 %t13, label %b5, label %b6
b6:
  store i8 0, ptr %j
  call void @use()
  ret void
}
define internal void @g52(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 127
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i16 0, ptr %i
  store i16 0, ptr %j
  %m0 = alloca i32
  store i32 3, ptr %m0
  br label %b0
b0:
  %t5 = load i16, ptr %i
  %t6 = sext i16 %t5 to i32
  %t7 = add i32 %t6, 3
  %t8 = trunc i32 %t7 to i16
  store i16 %t8, ptr %i
  call void @use()
  %t9 = icmp sge i32 %b, 3
  br i1 %t9, label %b1, label %b5
b1:
  br label %b4
b2:
  call void @use()
  br label %b6
b3:
  %t18 = load i16, ptr %i
  %t17 = icmp uge i16 %t18, 1
  br i1 %t17, label %b2, label %b7
b4:
  %t10 = load i16, ptr %i
  br label %b1
b5:
  call void @use()
  %t12 = load i16, ptr %j
  %t13 = sext i16 %t12 to i64
  %t14 = trunc i64 %t13 to i8
  %t15 = zext i8 %t14 to i64
  %t11 = icmp ule i64 %t15, 3
  br i1 %t11, label %b7, label %b2
b6:
  %t16 = load i16, ptr %i
  store i16 0, ptr %i
  br label %b4
b7:
  ret void
}
define void @f52(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i32 2, ptr %i
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  br label %b3
b1:
  call void @use()
  br label %b1
b2:
  call void @g52(i32 2, i32 3)
  br label %b3
b3:
  %t5 = load i32, ptr %i
  %t6 = trunc i32 %t5 to i8
  %t7 = add i8 %t6, 1
  %t8 = sext i8 %t7 to i32
  store i32 %t8, ptr %i
  ret void
}
define void @f53(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %a, 256
  store i32 %t1, ptr %s0
  store i32 127, ptr %i
  store i32 2, ptr %j
  store i16 256, ptr %k
  %m0 = alloca i16
  store i16 3, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  br label %b1
b1:
  store i32 0, ptr %i
  br label %b1
b2:
  %t2 = load i32, ptr %i
  %t3 = zext i32 %t2 to i64
  %t4 = add i64 %t3, 1
  %t5 = trunc i64 %t4 to i32
  store i32 %t5, ptr %i
  br label %b1
b3:
  call void @use()
  br label %b3
b4:
  %t6 = load i16, ptr %k
  %t7 = trunc i16 %t6 to i8
  %t8 = add i8 %t7, -1
  %t9 = sext i8 %t8 to i16
  store i16 %t9, ptr %k
  ret void
}
define internal void @g54(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 255
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i8 -1, ptr %i
  store i32 256, ptr %j
  %m0 = alloca i8
  store i8 3, ptr %m0
  %m1 = alloca i16
  store i16 2, ptr %m1
  br label %b0
b0:
  call void @use()
  call void @use()
  call void @use()
  %t5 = load i8, ptr %a.addr, align 1
  %t6 = zext i8 %t5 to i16
  %t4 = icmp eq i16 %t6, 2
  br i1 %t4, label %b3, label %b2
b1:
  %t13 = load i32, ptr %j
  %t14 = trunc i32 %t13 to i8
  %t15 = add i8 %t14, 1
  %t16 = sext i8 %t15 to i32
  store i32 %t16, ptr %j
  call void @use()
  call void @use()
  %t18 = load i32, ptr %j
  %t19 = zext i32 %t18 to i64
  %t20 = load i8, ptr %m0
  %t21 = sext i8 %t20 to i64
  %t17 = icmp sgt i64 %t21, %t19
  br i1 %t17, label %b2, label %b3
b2:
  ret void
b3:
  %t7 = load i8, ptr %i
  %t8 = sext i8 %t7 to i64
  %t9 = add i64 %t8, 1
  %t10 = trunc i64 %t9 to i8
  store i8 %t10, ptr %i
  %t12 = call i32 @input()
  %t11 = icmp slt i32 %t12, 2
  br i1 %t11, label %b1, label %b2
b4:
  %t22 = load i8, ptr %i
  %t24 = call i32 @input()
  %t23 = icmp slt i32 %t24, 1
  br i1 %t23, label %b5, label %b5
b5:
  %t25 = load i32, ptr %j
  call void @use()
  ret void
}
define void @f54(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i8 0, ptr %i
  store i16 255, ptr %j
  store i32 254, ptr %k
  %m0 = alloca i16
  store i16 1, ptr %m0
  br label %b0
b0:
  %t3 = load i8, ptr %i
  %t4 = add i8 %t3, 1
  store i8 %t4, ptr %i
  call void @g54(i32 0, i32 3)
  call void @use()
  %t6 = zext i32 %b to i64
  %t7 = trunc i64 %t6 to i32
  %t5 = icmp uge i32 %t7, 128
  br i1 %t5, label %b1, label %b4
b1:
  call void @use()
  call void @use()
  %t8 = load i16, ptr %j
  %t9 = zext i16 %t8 to i64
  %t10 = add i64 %t9, 1
  %t11 = trunc i64 %t10 to i16
  store i16 %t11, ptr %j
  %t12 = icmp ult i32 %b, 0
  br i1 %t12, label %b5, label %b5
b2:
  call void @g54(i32 256, i32 2)
  %t18 = load i16, ptr %j
  br label %b1
b3:
  call void @use()
  ret void
b4:
  call void @g54(i32 1, i32 3)
  store i8 1, ptr %i
  %t14 = load i8, ptr %i
  %t15 = zext i8 %t14 to i64
  %t16 = load i16, ptr %m0
  %t17 = zext i16 %t16 to i64
  %t13 = icmp ult i64 %t15, %t17
  br i1 %t13, label %b4, label %b5
b5:
  ret void
}
define void @f55(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 127
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i8 1, ptr %i
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i8
  store i8 0, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b5
b1:
  store i8 0, ptr %i
  ret void
b2:
  call void @use()
  %t10 = load i8, ptr %i
  br label %b4
b3:
  %t12 = load i8, ptr %i
  %t11 = icmp sle i8 %t12, -1
  br i1 %t11, label %b2, label %b6
b4:
  call void @use()
  %t14 = trunc i32 %a to i8
  %t13 = icmp ne i8 %t14, 1
  br i1 %t13, label %b6, label %b2
b5:
  store i8 0, ptr %i
  %t5 = load i8, ptr %i
  %t6 = add i8 %t5, -1
  store i8 %t6, ptr %i
  %t8 = load i8, ptr %i
  %t9 = zext i8 %t8 to i64
  %t7 = icmp ne i64 %t9, 257
  br i1 %t7, label %b6, label %b6
b6:
  ret void
}
define internal void @g56(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i32 1, ptr %i
  store i8 -2, ptr %j
  store i16 -1, ptr %k
  %m0 = alloca i16
  store i16 255, ptr %m0
  br label %b0
b0:
  %t6 = call i32 @input()
  %t5 = icmp slt i32 %t6, 1
  br i1 %t5, label %b1, label %b4
b1:
  %t7 = load i8, ptr %j
  br label %b3
b2:
  call void @use()
  call void @use()
  br label %b1
b3:
  call void @use()
  %t10 = load i32, ptr %i
  %t12 = load i8, ptr %j
  %t13 = add i8 %t12, -1
  store i8 %t13, ptr %j
  %t14 = zext i8 %t13 to i32
  %t11 = icmp eq i32 2, %t14
  br i1 %t11, label %b1, label %b4
b4:
  %t8 = load i32, ptr %i
  %t9 = add i32 %t8, 1
  store i32 %t9, ptr %i
  ret void
}
define void @f56(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 0, ptr %i
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  %t3 = load i32, ptr %i
  %t4 = zext i32 %t3 to i64
  %t5 = add i64 %t4, 1
  %t6 = trunc i64 %t5 to i32
  store i32 %t6, ptr %i
  %t8 = load i32, ptr %a.addr, align 1
  %t7 = icmp ugt i32 %t8, 127
  br i1 %t7, label %b3, label %b2
b1:
  call void @use()
  %t15 = load i32, ptr %i
  call void @g56(i32 %a, i32 1)
  %t17 = trunc i32 %a to i8
  %t18 = zext i8 %t17 to i32
  %t16 = icmp uge i32 %t18, 3
  br i1 %t16, label %b3, label %b3
b2:
  call void @g56(i32 2, i32 1)
  call void @use()
  call void @use()
  %t10 = load i32, ptr %i
  %t11 = trunc i32 %t10 to i16
  %t9 = icmp eq i16 %t11, 257
  br i1 %t9, label %b4, label %b4
b3:
  call void @use()
  %t13 = load i32, ptr %i
  %t14 = trunc i32 %t13 to i8
  %t12 = icmp uge i8 %t14, 1
  br i1 %t12, label %b1, label %b4
b4:
  ret void
}
define internal void @g57(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 0, ptr %i
  store i8 0, ptr %j
  store i64 0, ptr %k
  %m0 = alloca i16
  store i16 1, ptr %m0
  %m1 = alloca i8
  store i8 0, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b2
b1:
  %t3 = load i32, ptr %i
  %t4 = add i32 %t3, 256
  store i32 %t4, ptr %i
  %t5 = load i64, ptr %k
  %t6 = add i64 %t5, 1
  store i64 %t6, ptr %k
  call void @use()
  br label %b2
b2:
  call void @use()
  ret void
b3:
  call void @use()
  ret void
b4:
  call void @use()
  call void @use()
  %t8 = trunc i32 %a to i16
  %t9 = zext i16 %t8 to i64
  %t7 = icmp sge i64 %t9, 1
  br i1 %t7, label %b5, label %b5
b5:
  call void @use()
  ret void
}
define void @f57(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %a, 256
  store i32 %t2, ptr %s1
  store i32 -1, ptr %i
  %m0 = alloca i16
  store i16 3, ptr %m0
  %m1 = alloca i32
  store i32 255, ptr %m1
  br label %b0
b0:
  br label %b5
b1:
  %t7 = load i32, ptr %i
  %t8 = zext i32 %t7 to i64
  %t9 = add i64 %t8, 1
  %t10 = trunc i64 %t9 to i32
  store i32 %t10, ptr %i
  call void @use()
  br label %b2
b2:
  call void @g57(i32 1, i32 0)
  call void @use()
  call void @g57(i32 255, i32 %a)
  ret void
b3:
  call void @use()
  br label %b3
b4:
  %t14 = load i32, ptr %i
  %t13 = icmp ule i32 %t14, 3
  br i1 %t13, label %b6, label %b6
b5:
  store i32 0, ptr %i
  call void @use()
  %t4 = load i32, ptr %s0, align 1
  %t5 = sext i32 %t4 to i64
  %t6 = trunc i64 %t5 to i8
  %t3 = icmp ugt i8 %t6, -1
  br i1 %t3, label %b6, label %b1
b6:
  call void @g57(i32 3, i32 3)
  %t11 = load i32, ptr %i
  %t12 = add i32 %t11, 1
  store i32 %t12, ptr %i
  ret void
}
define void @f58(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 0
  store i32 %t3, ptr %s1
  store i16 127, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  %t4 = load i16, ptr %i
  %t5 = trunc i16 %t4 to i8
  %t6 = add i8 %t5, -1
  %t7 = sext i8 %t6 to i16
  store i16 %t7, ptr %i
  %t8 = load i16, ptr %i
  br label %b4
b1:
  br label %b5
b2:
  %t22 = load i16, ptr %i
  %t23 = sext i16 %t22 to i64
  %t24 = load i8, ptr %m0
  %t25 = zext i8 %t24 to i64
  %t21 = icmp sge i64 %t23, %t25
  br i1 %t21, label %b6, label %b5
b3:
  %t10 = trunc i32 %b to i16
  %t11 = sext i16 %t10 to i64
  %t9 = icmp ule i64 %t11, 0
  br i1 %t9, label %b6, label %b5
b4:
  call void @use()
  br label %b3
b5:
  %t12 = load i32, ptr %j
  %t13 = add i32 %t12, 1
  store i32 %t13, ptr %j
  %t14 = load i16, ptr %i
  %t16 = load i16, ptr %i
  %t17 = trunc i16 %t16 to i8
  %t18 = sext i8 %t17 to i32
  %t19 = trunc i32 %t18 to i8
  %t20 = load i8, ptr %m0
  %t15 = icmp sle i8 %t19, %t20
  br i1 %t15, label %b1, label %b6
b6:
  call void @use()
  ret void
}
define void @f59(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %k = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 2, ptr %i
  store i16 255, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i16
  store i16 256, ptr %m0
  br label %b0
b0:
  store i16 0, ptr %j
  %t4 = load i16, ptr %j
  %t5 = trunc i16 %t4 to i8
  %t6 = add i8 %t5, -1
  %t7 = sext i8 %t6 to i16
  store i16 %t7, ptr %j
  %t3 = icmp uge i16 %t7, 2
  br i1 %t3, label %b1, label %b2
b1:
  %t8 = load i8, ptr %k
  %t9 = zext i8 %t8 to i32
  %t10 = add i32 %t9, 255
  %t11 = trunc i32 %t10 to i8
  store i8 %t11, ptr %k
  br label %b2
b2:
  %t13 = load i8, ptr %k
  %t12 = icmp slt i8 -1, %t13
  br i1 %t12, label %b3, label %b3
b3:
  call void @use()
  %t15 = sext i32 %a to i64
  %t14 = icmp ne i64 %t15, 127
  br i1 %t14, label %b2, label %b5
b4:
  %t18 = load i8, ptr %k
  call void @use()
  %t20 = call i32 @input()
  %t19 = icmp slt i32 %t20, 1
  br i1 %t19, label %b5, label %b2
b5:
  %t16 = load i32, ptr %i
  %t17 = add i32 %t16, 2
  store i32 %t17, ptr %i
  ret void
}
define void @f60(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 -1, ptr %i
  store i16 255, ptr %j
  %m0 = alloca i16
  store i16 255, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  call void @use()
  %t3 = load i32, ptr %i
  %t4 = trunc i32 %t3 to i8
  %t5 = add i8 %t4, 0
  %t6 = zext i8 %t5 to i32
  store i32 %t6, ptr %i
  br label %b1
b1:
  %t7 = load i16, ptr %j
  %t8 = zext i16 %t7 to i64
  %t9 = add i64 %t8, 1
  %t10 = trunc i64 %t9 to i16
  store i16 %t10, ptr %j
  br label %b2
b2:
  %t11 = load i16, ptr %j
  call void @use()
  %t13 = call i32 @input()
  %t12 = icmp slt i32 %t13, 3
  br i1 %t12, label %b2, label %b1
b3:
  call void @use()
  %t15 = load i32, ptr %i
  %t16 = trunc i32 %t15 to i8
  %t17 = sext i8 %t16 to i16
  %t18 = zext i16 %t17 to i64
  %t19 = load i16, ptr %m0
  %t20 = zext i16 %t19 to i64
  %t14 = icmp ugt i64 %t18, %t20
  br i1 %t14, label %b4, label %b2
b4:
  call void @use()
  br label %b2
b5:
  store i16 1, ptr %j
  ret void
}
define internal void @g61(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 256
  store i32 %t2, ptr %s1
  %s2 = alloca i16
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s2
  store i8 0, ptr %i
  %m0 = alloca i16
  store i16 1, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  store i8 1, ptr %i
  call void @use()
  %t5 = load i8, ptr %i
  %t6 = sext i8 %t5 to i64
  %t7 = add i64 %t6, 2
  %t8 = trunc i64 %t7 to i8
  store i8 %t8, ptr %i
  br label %b1
b1:
  br label %b1
b2:
  call void @use()
  %t10 = load i8, ptr %i
  %t11 = zext i8 %t10 to i64
  %t12 = trunc i64 %t11 to i8
  %t13 = zext i8 %t12 to i32
  %t9 = icmp ne i32 %t13, 3
  br i1 %t9, label %b6, label %b4
b3:
  call void @use()
  %t14 = icmp ule i32 %a, 0
  br i1 %t14, label %b4, label %b5
b4:
  call void @use()
  br label %b4
b5:
  call void @use()
  call void @use()
  br label %b2
b6:
  ret void
}
define void @f61(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %b, 127
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i32 2, ptr %i
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  call void @use()
  %t7 = load i32, ptr %i
  %t8 = trunc i32 %t7 to i8
  %t9 = add i8 %t8, 2
  %t10 = zext i8 %t9 to i32
  store i32 %t10, ptr %i
  %t12 = load i16, ptr %s1, align 1
  %t13 = trunc i16 %t12 to i8
  %t14 = zext i8 %t13 to i16
  %t15 = sext i16 %t14 to i64
  %t11 = icmp ugt i64 %t15, 3
  br i1 %t11, label %b1, label %b4
b1:
  call void @use()
  %t17 = load i32, ptr %i
  %t18 = trunc i32 %t17 to i8
  %t16 = icmp sgt i8 %t18, -1
  br i1 %t16, label %b5, label %b2
b2:
  br label %b4
b3:
  call void @use()
  call void @use()
  br label %b1
b4:
  call void @use()
  br label %b4
b5:
  call void @use()
  ret void
}
define void @f62(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i32 1, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i8
  store i8 2, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  %t5 = load i8, ptr %j
  %t6 = add i8 %t5, -1
  store i8 %t6, ptr %j
  call void @use()
  br label %b1
b1:
  %t8 = load i32, ptr %i
  %t9 = add i32 %t8, 3
  store i32 %t9, ptr %i
  %t10 = trunc i32 %t9 to i16
  %t11 = trunc i16 %t10 to i8
  %t12 = zext i8 %t11 to i64
  %t7 = icmp ne i64 %t12, 0
  br i1 %t7, label %b1, label %b1
b2:
  %t14 = load i32, ptr %i
  %t13 = icmp eq i32 %t14, -1
  br i1 %t13, label %b2, label %b5
b3:
  store i32 1, ptr %i
  call void @use()
  %t16 = load i32, ptr %i
  %t17 = trunc i32 %t16 to i8
  %t18 = zext i8 %t17 to i32
  %t19 = load i8, ptr %m0
  %t20 = zext i8 %t19 to i32
  %t15 = icmp ule i32 %t18, %t20
  br i1 %t15, label %b5, label %b3
b4:
  %t21 = load i32, ptr %i
  %t23 = load i8, ptr %j
  %t24 = load i8, ptr %m0
  %t22 = icmp sgt i8 %t23, %t24
  br i1 %t22, label %b3, label %b1
b5:
  call void @use()
  call void @use()
  ret void
}
define void @f63(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %a, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %a, 256
  store i32 %t2, ptr %s1
  %s2 = alloca i8
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s2
  store i32 0, ptr %i
  store i64 0, ptr %j
  %m0 = alloca i16
  store i16 1, ptr %m0
  br label %b0
b0:
  br label %b1
b1:
  store i64 0, ptr %j
  store i32 2, ptr %i
  %t6 = load i32, ptr %i
  %t7 = trunc i32 %t6 to i8
  %t5 = icmp eq i8 3, %t7
  br i1 %t5, label %b2, label %b3
b2:
  store i64 1, ptr %j
  call void @use()
  br label %b4
b3:
  %t8 = load i64, ptr %j
  store i32 2, ptr %i
  %t10 = load i32, ptr %i
  %t9 = icmp sgt i32 %t10, 0
  br i1 %t9, label %b4, label %b4
b4:
  ret void
}
define void @f64(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 255
  store i32 %t3, ptr %s1
  store i32 127, ptr %i
  store i64 127, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i32
  store i32 255, ptr %m1
  br label %b0
b0:
  %t5 = load i64, ptr %j
  %t6 = trunc i64 %t5 to i32
  %t4 = icmp uge i32 %t6, 254
  br i1 %t4, label %b1, label %b5
b1:
  br label %b4
b2:
  call void @use()
  %t16 = load i64, ptr %j
  %t17 = trunc i64 %t16 to i16
  %t18 = sext i16 %t17 to i32
  %t19 = trunc i32 %t18 to i8
  %t20 = load i32, ptr %m1
  %t21 = trunc i32 %t20 to i8
  %t15 = icmp slt i8 %t19, %t21
  br i1 %t15, label %b6, label %b1
b3:
  call void @use()
  %t23 = load i64, ptr %j
  %t24 = trunc i64 %t23 to i16
  %t22 = icmp sle i16 %t24, 3
  br i1 %t22, label %b5, label %b1
b4:
  %t12 = load i64, ptr %j
  %t13 = load i32, ptr %i
  %t14 = add i32 %t13, 3
  store i32 %t14, ptr %i
  br label %b2
b5:
  %t7 = load i64, ptr %j
  %t8 = add i64 %t7, 1
  store i64 %t8, ptr %j
  call void @use()
  %t10 = load i32, ptr %i
  %t11 = trunc i32 %t10 to i8
  %t9 = icmp ne i8 %t11, 0
  br i1 %t9, label %b6, label %b6
b6:
  store i64 2, ptr %j
  ret void
}
define internal void @g65(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 0
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 0
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i64 2, ptr %i
  %m0 = alloca i16
  store i16 255, ptr %m0
  %m1 = alloca i8
  store i8 2, ptr %m1
  br label %b0
b0:
  store i64 1, ptr %i
  br label %b6
b1:
  %t9 = load i64, ptr %i
  %t10 = trunc i64 %t9 to i32
  %t8 = icmp sge i32 %t10, 255
  br i1 %t8, label %b4, label %b2
b2:
  call void @use()
  store i64 2, ptr %i
  ret void
b3:
  %t12 = load i64, ptr %i
  %t13 = trunc i64 %t12 to i32
  %t14 = trunc i32 %t13 to i16
  %t15 = zext i16 %t14 to i64
  %t16 = load i8, ptr %m1
  %t17 = zext i8 %t16 to i64
  %t11 = icmp ult i64 %t15, %t17
  br i1 %t11, label %b4, label %b4
b4:
  call void @use()
  %t18 = load i64, ptr %i
  %t19 = add i64 %t18, 1
  store i64 %t19, ptr %i
  %t21 = load i64, ptr %i
  %t20 = icmp ule i64 257, %t21
  br i1 %t20, label %b6, label %b6
b5:
  %t22 = load i64, ptr %i
  %t24 = load i8, ptr %s0, align 1
  %t23 = icmp eq i8 %t24, 0
  br i1 %t23, label %b6, label %b6
b6:
  %t6 = load i64, ptr %i
  %t7 = add i64 %t6, 1
  store i64 %t7, ptr %i
  call void @use()
  ret void
}
define void @f65(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 127
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 1
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i8 -1, ptr %i
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i32
  store i32 256, ptr %m1
  br label %b0
b0:
  %t7 = load i8, ptr %i
  %t8 = sext i8 %t7 to i32
  %t9 = trunc i32 %t8 to i8
  %t10 = sext i8 %t9 to i64
  %t11 = load i64, ptr %m0
  %t6 = icmp slt i64 %t10, %t11
  br i1 %t6, label %b2, label %b3
b1:
  %t33 = load i8, ptr %i
  %t34 = zext i8 %t33 to i64
  %t35 = trunc i64 %t34 to i16
  %t32 = icmp sle i16 %t35, 1
  br i1 %t32, label %b6, label %b3
b2:
  %t12 = load i8, ptr %i
  %t13 = zext i8 %t12 to i64
  %t14 = add i64 %t13, 3
  %t15 = trunc i64 %t14 to i8
  store i8 %t15, ptr %i
  %t17 = load i8, ptr %i
  %t18 = load i32, ptr %m1
  %t19 = trunc i32 %t18 to i8
  %t16 = icmp sge i8 %t17, %t19
  br i1 %t16, label %b4, label %b4
b3:
  %t20 = load i8, ptr %i
  %t21 = sext i8 %t20 to i32
  %t22 = add i32 %t21, 255
  %t23 = trunc i32 %t22 to i8
  store i8 %t23, ptr %i
  call void @g65(i32 255, i32 %b)
  %t25 = load i16, ptr %s1, align 1
  %t26 = trunc i16 %t25 to i8
  %t27 = sext i8 %t26 to i64
  %t24 = icmp sle i64 %t27, 2
  br i1 %t24, label %b4, label %b6
b4:
  call void @g65(i32 3, i32 3)
  call void @use()
  %t29 = load i16, ptr %s1, align 1
  %t30 = trunc i16 %t29 to i8
  %t31 = sext i8 %t30 to i64
  %t28 = icmp sle i64 %t31, 2
  br i1 %t28, label %b5, label %b5
b5:
  call void @use()
  br label %b6
b6:
  store i8 0, ptr %i
  ret void
}
define void @f66(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %k = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i8 0, ptr %i
  store i16 256, ptr %j
  store i16 -1, ptr %k
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  %t4 = call i32 @input()
  %t3 = icmp slt i32 %t4, 3
  br i1 %t3, label %b6, label %b5
b1:
  %t15 = load i16, ptr %j
  %t17 = load i32, ptr %a.addr, align 1
  %t16 = icmp ule i32 %t17, 1
  br i1 %t16, label %b4, label %b4
b2:
  %t14 = load i16, ptr %j
  %t13 = icmp ne i16 %t14, 2
  br i1 %t13, label %b5, label %b4
b3:
  call void @use()
  %t18 = load i16, ptr %j
  %t20 = load i32, ptr %a.addr, align 1
  %t19 = icmp ule i32 %t20, 1
  br i1 %t19, label %b1, label %b4
b4:
  %t5 = load i8, ptr %i
  %t6 = add i8 %t5, -1
  store i8 %t6, ptr %i
  %t8 = load i8, ptr %a.addr, align 1
  %t9 = zext i8 %t8 to i16
  %t10 = zext i16 %t9 to i32
  %t7 = icmp ule i32 %t10, 1
  br i1 %t7, label %b5, label %b7
b5:
  %t11 = load i16, ptr %j
  %t12 = add i16 %t11, 2
  store i16 %t12, ptr %j
  br label %b2
b6:
  call void @use()
  call void @use()
  call void @use()
  br label %b4
b7:
  call void @use()
  ret void
}
define void @f67(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 1
  store i32 %t2, ptr %s1
  store i16 256, ptr %i
  store i32 -1, ptr %j
  %m0 = alloca i16
  store i16 1, ptr %m0
  %m1 = alloca i32
  store i32 256, ptr %m1
  br label %b0
b0:
  store i16 1, ptr %i
  br label %b1
b1:
  %t3 = load i16, ptr %i
  %t4 = sext i16 %t3 to i64
  %t5 = add i64 %t4, 3
  %t6 = trunc i64 %t5 to i16
  store i16 %t6, ptr %i
  call void @use()
  %t8 = load i16, ptr %i
  %t7 = icmp slt i16 %t8, 1
  br i1 %t7, label %b3, label %b1
b2:
  call void @use()
  call void @use()
  %t10 = zext i32 %a to i64
  %t9 = icmp sge i64 %t10, 1
  br i1 %t9, label %b3, label %b3
b3:
  call void @use()
  ret void
}
define void @f68(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  store i8 -2, ptr %i
  store i64 254, ptr %j
  %m0 = alloca i32
  store i32 257, ptr %m0
  %m1 = alloca i8
  store i8 2, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b2
b1:
  call void @use()
  br label %b5
b2:
  call void @use()
  call void @use()
  %t4 = load i64, ptr %j
  %t5 = trunc i64 %t4 to i8
  %t6 = add i8 %t5, 1
  %t7 = sext i8 %t6 to i64
  store i64 %t7, ptr %j
  br label %b6
b3:
  store i64 0, ptr %j
  call void @use()
  %t20 = load i64, ptr %j
  %t21 = trunc i64 %t20 to i8
  %t22 = sext i8 %t21 to i64
  %t23 = load i8, ptr %m1
  %t24 = sext i8 %t23 to i64
  %t19 = icmp sge i64 %t22, %t24
  br i1 %t19, label %b5, label %b7
b4:
  %t25 = load i64, ptr %j
  br label %b1
b5:
  %t13 = load i8, ptr %i
  %t14 = add i8 %t13, 3
  store i8 %t14, ptr %i
  %t16 = load i8, ptr %s1, align 1
  %t17 = sext i8 %t16 to i64
  %t18 = trunc i64 %t17 to i32
  %t15 = icmp uge i32 %t18, 1
  br i1 %t15, label %b6, label %b3
b6:
  store i64 0, ptr %j
  %t9 = load i8, ptr %s1, align 1
  %t10 = sext i8 %t9 to i64
  %t11 = trunc i64 %t10 to i32
  %t12 = trunc i32 %t11 to i8
  %t8 = icmp uge i8 %t12, 1
  br i1 %t8, label %b7, label %b1
b7:
  call void @use()
  call void @use()
  ret void
}
define internal void @g69(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i64 254, ptr %i
  store i16 255, ptr %j
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t3 = load i16, ptr %j
  %t4 = zext i16 %t3 to i64
  %t5 = add i64 %t4, 1
  %t6 = trunc i64 %t5 to i16
  store i16 %t6, ptr %j
  call void @use()
  %t8 = load i64, ptr %i
  %t9 = trunc i64 %t8 to i16
  %t7 = icmp sle i16 255, %t9
  br i1 %t7, label %b6, label %b6
b1:
  %t17 = load i16, ptr %j
  %t18 = load i32, ptr %m0
  %t19 = trunc i32 %t18 to i16
  %t16 = icmp eq i16 %t19, %t17
  br i1 %t16, label %b2, label %b2
b2:
  call void @use()
  call void @use()
  %t21 = trunc i32 %b to i16
  %t20 = icmp sle i16 %t21, 2
  br i1 %t20, label %b3, label %b2
b3:
  %t22 = load i16, ptr %j
  store i64 0, ptr %i
  %t24 = trunc i32 %b to i16
  %t23 = icmp sle i16 %t24, 2
  br i1 %t23, label %b6, label %b6
b4:
  call void @use()
  call void @use()
  %t26 = load i64, ptr %i
  %t27 = add i64 %t26, 1
  store i64 %t27, ptr %i
  %t28 = load i32, ptr %m0
  %t29 = zext i32 %t28 to i64
  %t25 = icmp ult i64 %t27, %t29
  br i1 %t25, label %b1, label %b5
b5:
  %t30 = load i64, ptr %i
  %t31 = add i64 %t30, 255
  store i64 %t31, ptr %i
  store i16 1, ptr %j
  %t33 = load i64, ptr %i
  %t34 = load i32, ptr %m0
  %t35 = sext i32 %t34 to i64
  %t32 = icmp uge i64 %t33, %t35
  br i1 %t32, label %b3, label %b6
b6:
  %t10 = load i16, ptr %j
  %t11 = add i16 %t10, 3
  store i16 %t11, ptr %j
  %t12 = load i16, ptr %j
  %t13 = trunc i16 %t12 to i8
  %t14 = add i8 %t13, -1
  %t15 = zext i8 %t14 to i16
  store i16 %t15, ptr %j
  ret void
}
define void @f69(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i16 0, ptr %i
  %m0 = alloca i16
  store i16 2, ptr %m0
  br label %b0
b0:
  %t6 = load i16, ptr %i
  %t7 = sext i16 %t6 to i32
  %t8 = trunc i32 %t7 to i16
  %t5 = icmp uge i16 2, %t8
  br i1 %t5, label %b1, label %b1
b1:
  %t9 = load i16, ptr %i
  %t10 = add i16 %t9, 1
  store i16 %t10, ptr %i
  call void @use()
  %t12 = load i16, ptr %i
  %t13 = load i16, ptr %m0
  %t11 = icmp ugt i16 %t12, %t13
  br i1 %t11, label %b3, label %b3
b2:
  %t15 = load i16, ptr %i
  %t16 = sext i16 %t15 to i32
  %t17 = sext i32 %t16 to i64
  %t18 = trunc i64 %t17 to i16
  %t14 = icmp ugt i16 %t18, 4
  br i1 %t14, label %b5, label %b4
b3:
  ret void
b4:
  br label %b2
b5:
  call void @g69(i32 %b, i32 %a)
  ret void
}
define internal void @g70(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i8 0, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i32
  store i32 3, ptr %m0
  %m1 = alloca i16
  store i16 3, ptr %m1
  br label %b0
b0:
  %t3 = load i8, ptr %j
  %t4 = add i8 %t3, 1
  store i8 %t4, ptr %j
  %t6 = load i8, ptr %j
  %t7 = load i16, ptr %m1
  %t8 = trunc i16 %t7 to i8
  %t5 = icmp slt i8 %t6, %t8
  br i1 %t5, label %b1, label %b3
b1:
  call void @use()
  %t9 = load i8, ptr %i
  %t10 = add i8 %t9, 1
  store i8 %t10, ptr %i
  %t12 = load i8, ptr %i
  %t13 = sext i8 %t12 to i32
  %t11 = icmp uge i32 1, %t13
  br i1 %t11, label %b2, label %b1
b2:
  %t17 = load i8, ptr %j
  %t18 = zext i8 %t17 to i16
  %t16 = icmp ule i16 1, %t18
  br i1 %t16, label %b3, label %b3
b3:
  %t14 = load i8, ptr %i
  %t15 = add i8 %t14, 2
  store i8 %t15, ptr %i
  ret void
}
define void @f70(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 255
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i64 -1, ptr %i
  store i8 -2, ptr %j
  %m0 = alloca i8
  store i8 3, ptr %m0
  br label %b0
b0:
  call void @use()
  %t5 = load i16, ptr %s1, align 1
  %t6 = zext i16 %t5 to i64
  %t7 = trunc i64 %t6 to i8
  %t4 = icmp ule i8 %t7, 0
  br i1 %t4, label %b1, label %b3
b1:
  call void @use()
  %t9 = sext i32 %b to i64
  %t8 = icmp sle i64 %t9, 1
  br i1 %t8, label %b3, label %b2
b2:
  %t12 = load i64, ptr %i
  %t13 = trunc i64 %t12 to i8
  %t14 = add i8 %t13, 2
  %t15 = sext i8 %t14 to i64
  store i64 %t15, ptr %i
  br label %b3
b3:
  %t10 = load i8, ptr %j
  %t11 = add i8 %t10, 1
  store i8 %t11, ptr %j
  ret void
}
define internal void @g71(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i64 254, ptr %i
  store i64 0, ptr %j
  %m0 = alloca i16
  store i16 256, ptr %m0
  br label %b0
b0:
  call void @use()
  call void @use()
  br label %b2
b1:
  %t10 = load i64, ptr %j
  %t11 = trunc i64 %t10 to i8
  %t12 = zext i8 %t11 to i16
  %t13 = sext i16 %t12 to i32
  %t9 = icmp ult i32 1, %t13
  br i1 %t9, label %b1, label %b2
b2:
  call void @use()
  %t5 = load i64, ptr %i
  %t6 = add i64 %t5, 2
  store i64 %t6, ptr %i
  %t7 = load i64, ptr %j
  %t8 = add i64 %t7, 1
  store i64 %t8, ptr %j
  ret void
}
define void @f71(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i8 2, ptr %i
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t6 = load i8, ptr %s0, align 1
  %t7 = zext i8 %t6 to i64
  %t5 = icmp ule i64 %t7, 1
  br i1 %t5, label %b1, label %b3
b1:
  call void @use()
  %t8 = load i8, ptr %i
  store i8 1, ptr %i
  ret void
b2:
  call void @use()
  store i8 0, ptr %i
  %t13 = load i8, ptr %i
  %t14 = add i8 %t13, 2
  store i8 %t14, ptr %i
  %t16 = load i8, ptr %i
  %t17 = sext i8 %t16 to i32
  %t18 = zext i32 %t17 to i64
  %t19 = load i32, ptr %m0
  %t20 = zext i32 %t19 to i64
  %t15 = icmp ule i64 %t18, %t20
  br i1 %t15, label %b2, label %b4
b3:
  call void @use()
  %t10 = call i32 @input()
  %t9 = icmp slt i32 %t10, 3
  br i1 %t9, label %b5, label %b5
b4:
  call void @use()
  call void @use()
  %t22 = load i8, ptr %s0, align 1
  %t23 = zext i8 %t22 to i64
  %t21 = icmp ule i64 %t23, 1
  br i1 %t21, label %b3, label %b5
b5:
  call void @use()
  call void @use()
  %t12 = load i8, ptr %i
  %t11 = icmp ult i8 1, %t12
  br i1 %t11, label %b1, label %b2
b6:
  ret void
}
define void @f72(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 127
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i32 256, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i8
  store i8 3, ptr %m0
  %m1 = alloca i32
  store i32 3, ptr %m1
  br label %b0
b0:
  %t7 = load i32, ptr %i
  %t8 = load i32, ptr %i
  %t9 = add i32 %t8, 1
  store i32 %t9, ptr %i
  %t11 = load i8, ptr %j
  %t12 = add i8 %t11, -1
  store i8 %t12, ptr %j
  %t13 = sext i8 %t12 to i32
  %t10 = icmp ugt i32 %t13, 254
  br i1 %t10, label %b2, label %b4
b1:
  %t22 = load i32, ptr %i
  %t23 = trunc i32 %t22 to i8
  %t24 = sext i8 %t23 to i32
  %t21 = icmp slt i32 %t24, 2
  br i1 %t21, label %b4, label %b5
b2:
  %t14 = load i8, ptr %j
  br label %b4
b3:
  call void @use()
  %t26 = load i32, ptr %a.addr, align 1
  %t27 = trunc i32 %t26 to i16
  %t25 = icmp ne i16 %t27, 1
  br i1 %t25, label %b5, label %b2
b4:
  %t15 = load i8, ptr %j
  call void @use()
  call void @use()
  %t17 = load i32, ptr %i
  %t18 = sext i32 %t17 to i64
  %t19 = trunc i64 %t18 to i16
  %t20 = zext i16 %t19 to i64
  %t16 = icmp ne i64 255, %t20
  br i1 %t16, label %b1, label %b3
b5:
  %t28 = load i32, ptr %i
  store i8 2, ptr %j
  ret void
}
define internal void @g73(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 1
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i32 256, ptr %i
  store i16 1, ptr %j
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  br label %b1
b1:
  call void @use()
  %t5 = load i16, ptr %j
  %t6 = zext i16 %t5 to i64
  %t7 = load i64, ptr %m0
  %t4 = icmp sgt i64 %t6, %t7
  br i1 %t4, label %b4, label %b3
b2:
  call void @use()
  call void @use()
  %t12 = load i16, ptr %j
  %t13 = add i16 %t12, 3
  store i16 %t13, ptr %j
  %t14 = sext i16 %t13 to i32
  %t15 = sext i32 %t14 to i64
  %t11 = icmp ult i64 2, %t15
  br i1 %t11, label %b3, label %b4
b3:
  %t8 = icmp sge i32 %b, 0
  br i1 %t8, label %b4, label %b4
b4:
  %t9 = load i32, ptr %i
  %t10 = add i32 %t9, 1
  store i32 %t10, ptr %i
  store i16 1, ptr %j
  store i32 0, ptr %i
  ret void
}
define void @f73(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i64
  %k = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 256
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %a, 127
  store i32 %t5, ptr %s2
  store i8 -2, ptr %i
  store i64 254, ptr %j
  store i64 2, ptr %k
  %m0 = alloca i64
  store i64 1, ptr %m0
  br label %b0
b0:
  call void @use()
  %t7 = load i8, ptr %s2, align 1
  %t8 = zext i8 %t7 to i64
  %t9 = trunc i64 %t8 to i32
  %t10 = trunc i32 %t9 to i8
  %t6 = icmp ule i8 %t10, 0
  br i1 %t6, label %b2, label %b2
b1:
  %t17 = load i8, ptr %i
  %t18 = add i8 %t17, 3
  store i8 %t18, ptr %i
  %t19 = load i64, ptr %j
  %t20 = add i64 %t19, 256
  store i64 %t20, ptr %j
  %t22 = load i8, ptr %i
  %t23 = zext i8 %t22 to i16
  %t24 = load i64, ptr %m0
  %t25 = trunc i64 %t24 to i16
  %t21 = icmp eq i16 %t23, %t25
  br i1 %t21, label %b3, label %b1
b2:
  %t12 = load i64, ptr %k
  %t13 = trunc i64 %t12 to i8
  %t14 = add i8 %t13, 1
  %t15 = sext i8 %t14 to i64
  store i64 %t15, ptr %k
  %t16 = trunc i64 %t15 to i16
  %t11 = icmp uge i16 %t16, 1
  br i1 %t11, label %b3, label %b2
b3:
  call void @g73(i32 0, i32 %b)
  ret void
}
define void @f74(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 255
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %b, 1
  store i32 %t4, ptr %s2
  store i32 0, ptr %i
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  %t5 = load i32, ptr %i
  %t6 = trunc i32 %t5 to i8
  %t7 = add i8 %t6, 1
  %t8 = sext i8 %t7 to i32
  store i32 %t8, ptr %i
  %t10 = load i32, ptr %s2, align 1
  %t9 = icmp sle i32 %t10, 256
  br i1 %t9, label %b6, label %b4
b1:
  call void @use()
  %t14 = load i32, ptr %i
  %t15 = load i32, ptr %m1
  %t13 = icmp uge i32 %t14, %t15
  br i1 %t13, label %b6, label %b6
b2:
  %t17 = load i32, ptr %i
  %t18 = trunc i32 %t17 to i8
  %t19 = load i32, ptr %m1
  %t20 = trunc i32 %t19 to i8
  %t16 = icmp eq i8 %t20, %t18
  br i1 %t16, label %b4, label %b3
b3:
  store i32 0, ptr %i
  call void @use()
  %t22 = load i32, ptr %i
  %t23 = trunc i32 %t22 to i16
  %t21 = icmp sge i16 1, %t23
  br i1 %t21, label %b2, label %b5
b4:
  %t12 = call i32 @input()
  %t11 = icmp slt i32 %t12, 2
  br i1 %t11, label %b6, label %b5
b5:
  ret void
b6:
  br label %b7
b7:
  call void @use()
  ret void
}
define void @f75(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 0
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  store i8 0, ptr %i
  %m0 = alloca i16
  store i16 256, ptr %m0
  %m1 = alloca i64
  store i64 255, ptr %m1
  br label %b0
b0:
  store i8 0, ptr %i
  %t5 = load i8, ptr %i
  %t4 = icmp eq i8 1, %t5
  br i1 %t4, label %b4, label %b3
b1:
  %t24 = call i32 @input()
  %t23 = icmp slt i32 %t24, 2
  br i1 %t23, label %b4, label %b7
b2:
  %t25 = load i8, ptr %i
  %t26 = load i8, ptr %i
  br label %b1
b3:
  call void @use()
  %t7 = load i8, ptr %i
  %t8 = add i8 %t7, -1
  store i8 %t8, ptr %i
  %t9 = zext i8 %t8 to i16
  %t6 = icmp slt i16 %t9, 255
  br i1 %t6, label %b5, label %b6
b4:
  %t10 = load i8, ptr %i
  %t12 = load i16, ptr %a.addr, align 1
  %t13 = sext i16 %t12 to i64
  %t14 = trunc i64 %t13 to i32
  %t15 = trunc i32 %t14 to i16
  %t11 = icmp sgt i16 %t15, 256
  br i1 %t11, label %b7, label %b3
b5:
  %t16 = load i8, ptr %i
  call void @use()
  %t18 = load i16, ptr %a.addr, align 1
  %t19 = sext i16 %t18 to i64
  %t20 = trunc i64 %t19 to i32
  %t21 = trunc i32 %t20 to i16
  %t17 = icmp sgt i16 %t21, 256
  br i1 %t17, label %b6, label %b6
b6:
  br label %b5
b7:
  call void @use()
  %t22 = load i8, ptr %i
  ret void
}
define internal void @g76(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %b, 1
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i16 127, ptr %i
  store i64 -1, ptr %j
  %m0 = alloca i8
  store i8 3, ptr %m0
  br label %b0
b0:
  %t7 = load i64, ptr %j
  %t8 = trunc i64 %t7 to i32
  %t9 = add i32 %t8, 255
  %t10 = zext i32 %t9 to i64
  store i64 %t10, ptr %j
  %t12 = sext i32 %a to i64
  %t11 = icmp ugt i64 %t12, 255
  br i1 %t11, label %b1, label %b2
b1:
  %t13 = load i16, ptr %i
  %t14 = add i16 %t13, 1
  store i16 %t14, ptr %i
  br label %b1
b2:
  %t16 = load i64, ptr %j
  %t15 = icmp ult i64 %t16, 2
  br i1 %t15, label %b1, label %b3
b3:
  call void @use()
  ret void
}
define void @f76(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 0
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 1
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i32 0, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i8
  store i8 0, ptr %m0
  br label %b0
b0:
  %t6 = load i32, ptr %i
  %t7 = add i32 %t6, 2
  store i32 %t7, ptr %i
  br label %b1
b1:
  call void @use()
  store i32 0, ptr %j
  br label %b1
b2:
  %t9 = trunc i32 %a to i8
  %t8 = icmp slt i8 %t9, 0
  br i1 %t8, label %b1, label %b4
b3:
  store i32 0, ptr %i
  call void @use()
  %t11 = trunc i32 %a to i8
  %t10 = icmp slt i8 %t11, 0
  br i1 %t10, label %b4, label %b2
b4:
  br label %b2
b5:
  call void @use()
  ret void
}
define void @f77(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 0, ptr %i
  %m0 = alloca i64
  store i64 255, ptr %m0
  br label %b0
b0:
  call void @use()
  br label %b1
b1:
  %t4 = load i32, ptr %i
  %t5 = zext i32 %t4 to i64
  %t3 = icmp uge i64 %t5, 254
  br i1 %t3, label %b5, label %b3
b2:
  %t11 = load i32, ptr %i
  %t12 = trunc i32 %t11 to i16
  %t10 = icmp ugt i16 1, %t12
  br i1 %t10, label %b3, label %b3
b3:
  %t6 = load i32, ptr %i
  %t7 = sext i32 %t6 to i64
  %t8 = add i64 %t7, 1
  %t9 = trunc i64 %t8 to i32
  store i32 %t9, ptr %i
  call void @use()
  br label %b1
b4:
  br label %b3
b5:
  call void @use()
  ret void
}
define void @f78(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 255
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i32 254, ptr %i
  store i8 1, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i32
  store i32 257, ptr %m0
  %m1 = alloca i16
  store i16 257, ptr %m1
  br label %b0
b0:
  %t5 = load i32, ptr %i
  %t6 = add i32 %t5, 1
  store i32 %t6, ptr %i
  %t4 = icmp sgt i32 %t6, 256
  br i1 %t4, label %b2, label %b2
b1:
  %t8 = load i8, ptr %j
  %t9 = sext i8 %t8 to i32
  %t10 = add i32 %t9, 1
  %t11 = trunc i32 %t10 to i8
  store i8 %t11, ptr %j
  call void @use()
  br label %b2
b2:
  %t7 = load i8, ptr %k
  call void @use()
  ret void
}
define void @f79(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 127
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 0
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i8 -1, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i16
  store i16 3, ptr %m1
  br label %b0
b0:
  call void @use()
  %t6 = load i8, ptr %j
  %t8 = load i32, ptr %a.addr, align 1
  %t9 = trunc i32 %t8 to i8
  %t10 = sext i8 %t9 to i64
  %t11 = trunc i64 %t10 to i8
  %t7 = icmp ugt i8 %t11, 3
  br i1 %t7, label %b2, label %b2
b1:
  %t22 = load i8, ptr %j
  %t23 = zext i8 %t22 to i64
  %t24 = add i64 %t23, 1
  %t25 = trunc i64 %t24 to i8
  store i8 %t25, ptr %j
  br label %b2
b2:
  %t12 = load i8, ptr %i
  %t13 = sext i8 %t12 to i64
  %t14 = add i64 %t13, 256
  %t15 = trunc i64 %t14 to i8
  store i8 %t15, ptr %i
  %t17 = load i32, ptr %a.addr, align 1
  %t18 = trunc i32 %t17 to i8
  %t19 = sext i8 %t18 to i64
  %t20 = trunc i64 %t19 to i8
  %t16 = icmp ugt i8 %t20, 3
  br i1 %t16, label %b4, label %b4
b3:
  call void @use()
  %t27 = load i8, ptr %i
  %t28 = zext i8 %t27 to i32
  %t26 = icmp sle i32 3, %t28
  br i1 %t26, label %b4, label %b4
b4:
  %t21 = load i8, ptr %j
  ret void
}
define void @f80(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 256
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i64 1, ptr %i
  store i32 127, ptr %j
  %m0 = alloca i8
  store i8 -1, ptr %m0
  br label %b0
b0:
  call void @use()
  br label %b3
b1:
  %t6 = load i32, ptr %s0, align 1
  %t7 = sext i32 %t6 to i64
  %t8 = trunc i64 %t7 to i32
  %t5 = icmp sge i32 %t8, 255
  br i1 %t5, label %b3, label %b3
b2:
  br label %b1
b3:
  %t4 = load i64, ptr %i
  br label %b4
b4:
  call void @use()
  ret void
}
define internal void @g81(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 256
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 255
  store i32 %t4, ptr %s2
  store i32 0, ptr %i
  store i64 0, ptr %j
  %m0 = alloca i16
  store i16 255, ptr %m0
  br label %b0
b0:
  %t5 = load i32, ptr %i
  %t6 = zext i32 %t5 to i64
  %t7 = add i64 %t6, 2
  %t8 = trunc i64 %t7 to i32
  store i32 %t8, ptr %i
  br label %b1
b1:
  store i64 0, ptr %j
  br label %b2
b2:
  %t9 = load i64, ptr %j
  %t10 = load i32, ptr %i
  ret void
b3:
  %t11 = load i64, ptr %j
  %t12 = trunc i64 %t11 to i32
  %t13 = add i32 %t12, 256
  %t14 = zext i32 %t13 to i64
  store i64 %t14, ptr %j
  br label %b1
b4:
  store i64 0, ptr %j
  call void @use()
  ret void
}
define void @f81(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  store i32 1, ptr %i
  %m0 = alloca i16
  store i16 2, ptr %m0
  %m1 = alloca i64
  store i64 256, ptr %m1
  br label %b0
b0:
  %t2 = load i32, ptr %i
  %t3 = sext i32 %t2 to i64
  %t4 = add i64 %t3, 2
  %t5 = trunc i64 %t4 to i32
  store i32 %t5, ptr %i
  %t6 = load i32, ptr %i
  %t8 = load i32, ptr %i
  %t7 = icmp eq i32 %t8, 255
  br i1 %t7, label %b1, label %b2
b1:
  call void @use()
  call void @use()
  ret void
b2:
  call void @use()
  ret void
}
define internal void @g82(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 127
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i64 2, ptr %i
  store i16 2, ptr %j
  %m0 = alloca i32
  store i32 1, ptr %m0
  %m1 = alloca i32
  store i32 256, ptr %m1
  br label %b0
b0:
  %t4 = load i16, ptr %j
  %t5 = load i64, ptr %i
  call void @use()
  %t7 = load i16, ptr %j
  %t8 = sext i16 %t7 to i64
  %t9 = add i64 %t8, 1
  %t10 = trunc i64 %t9 to i16
  store i16 %t10, ptr %j
  %t11 = trunc i64 %t9 to i32
  %t6 = icmp sgt i32 0, %t11
  br i1 %t6, label %b2, label %b4
b1:
  %t26 = load i64, ptr %i
  %t27 = add i64 %t26, 1
  store i64 %t27, ptr %i
  %t29 = load i16, ptr %j
  %t30 = zext i16 %t29 to i64
  %t31 = trunc i64 %t30 to i8
  %t28 = icmp ugt i8 %t31, 1
  br i1 %t28, label %b2, label %b7
b2:
  %t13 = call i32 @input()
  %t12 = icmp slt i32 %t13, 1
  br i1 %t12, label %b5, label %b3
b3:
  call void @use()
  %t18 = load i32, ptr %s0, align 1
  %t19 = sext i32 %t18 to i64
  %t17 = icmp sge i64 %t19, 1
  br i1 %t17, label %b7, label %b6
b4:
  call void @use()
  %t15 = trunc i32 %b to i16
  %t16 = trunc i16 %t15 to i8
  %t14 = icmp uge i8 %t16, -1
  br i1 %t14, label %b4, label %b2
b5:
  call void @use()
  %t21 = sext i32 %a to i64
  %t22 = trunc i64 %t21 to i8
  %t20 = icmp ugt i8 %t22, -128
  br i1 %t20, label %b3, label %b6
b6:
  call void @use()
  %t24 = sext i32 %a to i64
  %t25 = trunc i64 %t24 to i8
  %t23 = icmp ugt i8 %t25, -128
  br i1 %t23, label %b1, label %b7
b7:
  call void @use()
  ret void
}
define void @f82(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i8 0, ptr %i
  store i8 -2, ptr %j
  %m0 = alloca i64
  store i64 256, ptr %m0
  %m1 = alloca i64
  store i64 257, ptr %m1
  br label %b0
b0:
  %t3 = load i8, ptr %j
  %t4 = sext i8 %t3 to i32
  %t5 = add i32 %t4, 1
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %j
  %t8 = load i8, ptr %i
  %t9 = zext i8 %t8 to i64
  %t10 = trunc i64 %t9 to i16
  %t11 = trunc i16 %t10 to i8
  %t7 = icmp uge i8 3, %t11
  br i1 %t7, label %b3, label %b3
b1:
  %t17 = load i8, ptr %i
  %t18 = zext i8 %t17 to i64
  %t19 = trunc i64 %t18 to i32
  %t16 = icmp sle i32 4, %t19
  br i1 %t16, label %b4, label %b2
b2:
  %t20 = load i8, ptr %i
  %t21 = add i8 %t20, 1
  store i8 %t21, ptr %i
  %t23 = load i8, ptr %j
  %t22 = icmp uge i8 %t23, 1
  br i1 %t22, label %b4, label %b4
b3:
  call void @use()
  call void @g82(i32 0, i32 1)
  %t13 = load i32, ptr %a.addr, align 1
  %t14 = trunc i32 %t13 to i8
  %t15 = zext i8 %t14 to i32
  %t12 = icmp ne i32 %t15, 256
  br i1 %t12, label %b4, label %b1
b4:
  call void @g82(i32 255, i32 2)
  ret void
}
define internal void @g83(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i32 255, ptr %i
  store i8 0, ptr %j
  store i32 255, ptr %k
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  %t4 = load i32, ptr %k
  %t5 = add i32 %t4, 255
  store i32 %t5, ptr %k
  call void @use()
  br label %b5
b1:
  call void @use()
  %t9 = load i32, ptr %i
  %t10 = sext i32 %t9 to i64
  %t11 = trunc i64 %t10 to i8
  %t12 = zext i8 %t11 to i64
  %t8 = icmp ult i64 257, %t12
  br i1 %t8, label %b3, label %b1
b2:
  call void @use()
  %t14 = load i32, ptr %a.addr, align 1
  %t15 = trunc i32 %t14 to i8
  %t13 = icmp eq i8 %t15, 1
  br i1 %t13, label %b6, label %b3
b3:
  call void @use()
  %t16 = load i8, ptr %j
  %t17 = zext i8 %t16 to i64
  %t18 = add i64 %t17, 1
  %t19 = trunc i64 %t18 to i8
  store i8 %t19, ptr %j
  %t21 = load i32, ptr %k
  %t22 = trunc i32 %t21 to i16
  %t23 = sext i16 %t22 to i64
  %t24 = load i32, ptr %m0
  %t25 = sext i32 %t24 to i64
  %t20 = icmp ugt i64 %t23, %t25
  br i1 %t20, label %b4, label %b1
b4:
  call void @use()
  %t26 = load i8, ptr %j
  %t28 = load i8, ptr %j
  %t29 = sext i8 %t28 to i32
  %t27 = icmp uge i32 2, %t29
  br i1 %t27, label %b3, label %b6
b5:
  %t6 = load i32, ptr %i
  %t7 = add i32 %t6, 1
  store i32 %t7, ptr %i
  call void @use()
  br label %b5
b6:
  ret void
}
define void @f83(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i32 0, ptr %i
  store i32 255, ptr %j
  %m0 = alloca i64
  store i64 1, ptr %m0
  br label %b0
b0:
  %t5 = load i32, ptr %j
  %t6 = trunc i32 %t5 to i8
  %t7 = add i8 %t6, -1
  %t8 = sext i8 %t7 to i32
  store i32 %t8, ptr %j
  call void @use()
  %t10 = load i32, ptr %a.addr, align 1
  %t11 = sext i32 %t10 to i64
  %t12 = trunc i64 %t11 to i8
  %t9 = icmp eq i8 %t12, 0
  br i1 %t9, label %b2, label %b2
b1:
  %t17 = load i32, ptr %i
  br label %b1
b2:
  %t13 = load i32, ptr %i
  %t14 = add i32 %t13, 255
  store i32 %t14, ptr %i
  %t16 = load i32, ptr %i
  %t15 = icmp ult i32 %t16, 255
  br i1 %t15, label %b1, label %b2
b3:
  call void @g83(i32 255, i32 2)
  br label %b3
b4:
  call void @use()
  %t18 = load i32, ptr %j
  ret void
}
define internal void @g84(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %a, 0
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i32 254, ptr %i
  store i32 0, ptr %j
  store i8 -1, ptr %k
  %m0 = alloca i64
  store i64 256, ptr %m0
  %m1 = alloca i8
  store i8 2, ptr %m1
  br label %b0
b0:
  call void @use()
  %t7 = load i32, ptr %j
  %t9 = load i8, ptr %k
  %t10 = add i8 %t9, 1
  store i8 %t10, ptr %k
  %t11 = sext i8 %t10 to i32
  %t12 = load i8, ptr %m1
  %t13 = sext i8 %t12 to i32
  %t8 = icmp eq i32 %t13, %t11
  br i1 %t8, label %b2, label %b2
b1:
  call void @use()
  %t14 = load i32, ptr %i
  store i32 0, ptr %j
  %t16 = load i8, ptr %k
  %t15 = icmp ugt i8 3, %t16
  br i1 %t15, label %b2, label %b3
b2:
  br label %b2
b3:
  %t17 = load i32, ptr %i
  %t18 = add i32 %t17, 3
  store i32 %t18, ptr %i
  ret void
}
define void @f84(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %b, 0
  store i32 %t5, ptr %s2
  store i8 0, ptr %i
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  %t7 = trunc i32 %a to i8
  %t6 = icmp sge i8 %t7, 3
  br i1 %t6, label %b2, label %b2
b1:
  %t13 = load i8, ptr %i
  %t14 = sext i8 %t13 to i64
  %t15 = load i8, ptr %m0
  %t16 = sext i8 %t15 to i64
  %t12 = icmp slt i64 %t14, %t16
  br i1 %t12, label %b2, label %b2
b2:
  %t8 = load i8, ptr %i
  %t9 = zext i8 %t8 to i64
  %t10 = add i64 %t9, 2
  %t11 = trunc i64 %t10 to i8
  store i8 %t11, ptr %i
  call void @use()
  call void @use()
  ret void
}
define internal void @g85(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  store i16 254, ptr %i
  store i32 255, ptr %j
  %m0 = alloca i16
  store i16 2, ptr %m0
  br label %b0
b0:
  %t2 = load i16, ptr %i
  %t3 = add i16 %t2, 3
  store i16 %t3, ptr %i
  call void @use()
  %t5 = load i16, ptr %i
  %t6 = trunc i16 %t5 to i8
  %t7 = zext i8 %t6 to i64
  %t4 = icmp ne i64 1, %t7
  br i1 %t4, label %b2, label %b3
b1:
  store i16 0, ptr %i
  %t9 = load i32, ptr %j
  %t10 = trunc i32 %t9 to i8
  %t11 = add i8 %t10, 1
  %t12 = sext i8 %t11 to i32
  store i32 %t12, ptr %j
  br label %b3
b2:
  call void @use()
  %t8 = icmp eq i32 %b, 255
  br i1 %t8, label %b4, label %b4
b3:
  call void @use()
  call void @use()
  call void @use()
  br label %b1
b4:
  ret void
}
define void @f85(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i64 127, ptr %i
  %m0 = alloca i8
  store i8 2, ptr %m0
  %m1 = alloca i8
  store i8 3, ptr %m1
  br label %b0
b0:
  call void @use()
  call void @use()
  call void @g85(i32 2, i32 1)
  %t6 = load i64, ptr %i
  %t7 = trunc i64 %t6 to i8
  %t8 = zext i8 %t7 to i16
  %t5 = icmp sgt i16 %t8, 4
  br i1 %t5, label %b2, label %b3
b1:
  %t21 = load i64, ptr %i
  %t22 = trunc i64 %t21 to i8
  %t23 = load i8, ptr %m1
  %t20 = icmp ule i8 %t22, %t23
  br i1 %t20, label %b2, label %b3
b2:
  %t10 = call i32 @input()
  %t9 = icmp slt i32 %t10, 3
  br i1 %t9, label %b2, label %b5
b3:
  %t11 = load i64, ptr %i
  %t12 = trunc i64 %t11 to i32
  %t13 = add i32 %t12, 3
  %t14 = sext i32 %t13 to i64
  store i64 %t14, ptr %i
  br label %b3
b4:
  %t25 = call i32 @input()
  %t24 = icmp slt i32 %t25, 2
  br i1 %t24, label %b1, label %b5
b5:
  %t15 = load i64, ptr %i
  call void @use()
  %t17 = load i64, ptr %i
  %t18 = load i8, ptr %m1
  %t19 = sext i8 %t18 to i64
  %t16 = icmp eq i64 %t19, %t17
  br i1 %t16, label %b3, label %b6
b6:
  ret void
}
define internal void @g86(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i64
  %k = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %a, 0
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i8 0, ptr %i
  store i64 254, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i64
  store i64 257, ptr %m0
  br label %b0
b0:
  %t7 = load i32, ptr %k
  %t9 = load i32, ptr %k
  %t10 = add i32 %t9, 1
  store i32 %t10, ptr %k
  %t11 = trunc i32 %t10 to i8
  %t12 = sext i8 %t11 to i64
  %t13 = load i64, ptr %m0
  %t8 = icmp ule i64 %t12, %t13
  br i1 %t8, label %b1, label %b1
b1:
  %t14 = load i64, ptr %j
  %t15 = add i64 %t14, 2
  store i64 %t15, ptr %j
  %t17 = load i32, ptr %k
  %t18 = trunc i32 %t17 to i16
  %t19 = zext i16 %t18 to i64
  %t20 = trunc i64 %t19 to i16
  %t16 = icmp sle i16 %t20, 3
  br i1 %t16, label %b3, label %b3
b2:
  %t26 = load i8, ptr %i
  call void @use()
  %t28 = load i8, ptr %i
  %t29 = zext i8 %t28 to i32
  %t30 = sext i32 %t29 to i64
  %t31 = trunc i64 %t30 to i16
  %t32 = load i64, ptr %m0
  %t33 = trunc i64 %t32 to i16
  %t27 = icmp sle i16 %t31, %t33
  br i1 %t27, label %b3, label %b3
b3:
  %t21 = load i8, ptr %i
  %t22 = sext i8 %t21 to i32
  %t23 = add i32 %t22, 1
  %t24 = trunc i32 %t23 to i8
  store i8 %t24, ptr %i
  %t25 = load i8, ptr %i
  ret void
}
define void @f86(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 0
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i32 256, ptr %i
  store i16 -1, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i64
  store i64 2, ptr %m1
  br label %b0
b0:
  call void @use()
  %t6 = icmp sgt i32 %b, 256
  br i1 %t6, label %b2, label %b6
b1:
  %t12 = load i16, ptr %j
  %t13 = load i8, ptr %m0
  %t14 = zext i8 %t13 to i16
  %t11 = icmp uge i16 %t12, %t14
  br i1 %t11, label %b7, label %b4
b2:
  %t7 = load i32, ptr %i
  store i32 0, ptr %i
  br label %b2
b3:
  br label %b4
b4:
  call void @use()
  %t15 = load i16, ptr %j
  %t16 = sext i16 %t15 to i64
  %t17 = add i64 %t16, 1
  %t18 = trunc i64 %t17 to i16
  store i16 %t18, ptr %j
  %t19 = icmp sgt i32 %b, 256
  br i1 %t19, label %b5, label %b7
b5:
  call void @use()
  call void @g86(i32 %b, i32 3)
  br label %b3
b6:
  call void @use()
  %t9 = load i32, ptr %i
  %t10 = trunc i32 %t9 to i8
  %t8 = icmp eq i8 %t10, 4
  br i1 %t8, label %b1, label %b2
b7:
  call void @use()
  ret void
}
define internal void @g87(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i16 0, ptr %i
  %m0 = alloca i16
  store i16 1, ptr %m0
  %m1 = alloca i16
  store i16 257, ptr %m1
  br label %b0
b0:
  %t5 = load i16, ptr %i
  call void @use()
  call void @use()
  %t7 = load i32, ptr %a.addr, align 1
  %t8 = trunc i32 %t7 to i16
  %t9 = sext i16 %t8 to i32
  %t6 = icmp sge i32 %t9, 1
  br i1 %t6, label %b3, label %b2
b1:
  br label %b2
b2:
  %t10 = load i16, ptr %i
  call void @use()
  %t11 = load i16, ptr %i
  %t12 = add i16 %t11, 1
  store i16 %t12, ptr %i
  %t14 = load i32, ptr %a.addr, align 1
  %t13 = icmp sge i32 %t14, 1
  br i1 %t13, label %b4, label %b5
b3:
  %t16 = load i16, ptr %i
  %t17 = trunc i16 %t16 to i8
  %t18 = zext i8 %t17 to i16
  %t19 = trunc i16 %t18 to i8
  %t15 = icmp ule i8 1, %t19
  br i1 %t15, label %b5, label %b2
b4:
  %t21 = load i16, ptr %i
  %t22 = load i16, ptr %m0
  %t20 = icmp slt i16 %t22, %t21
  br i1 %t20, label %b2, label %b6
b5:
  br label %b2
b6:
  %t24 = load i16, ptr %i
  %t25 = trunc i16 %t24 to i8
  %t26 = zext i8 %t25 to i64
  %t27 = trunc i64 %t26 to i8
  %t28 = load i16, ptr %m1
  %t29 = trunc i16 %t28 to i8
  %t23 = icmp ule i8 %t29, %t27
  br i1 %t23, label %b7, label %b7
b7:
  call void @use()
  ret void
}
define void @f87(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 127
  store i32 %t3, ptr %s1
  store i8 -2, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  %t4 = load i8, ptr %i
  store i8 0, ptr %j
  %t5 = load i8, ptr %j
  %t7 = load i8, ptr %i
  %t8 = add i8 %t7, -1
  store i8 %t8, ptr %i
  %t9 = zext i8 %t8 to i32
  %t10 = trunc i32 %t9 to i8
  %t11 = zext i8 %t10 to i16
  %t6 = icmp sle i16 %t11, 254
  br i1 %t6, label %b2, label %b4
b1:
  br label %b3
b2:
  store i8 0, ptr %j
  %t12 = load i8, ptr %j
  %t13 = sext i8 %t12 to i32
  %t14 = add i32 %t13, 256
  %t15 = trunc i32 %t14 to i8
  store i8 %t15, ptr %j
  %t17 = load i8, ptr %i
  %t18 = zext i8 %t17 to i64
  %t19 = trunc i64 %t18 to i8
  %t20 = zext i8 %t19 to i32
  %t16 = icmp sle i32 1, %t20
  br i1 %t16, label %b4, label %b2
b3:
  call void @use()
  call void @use()
  %t22 = load i8, ptr %j
  %t23 = zext i8 %t22 to i64
  %t21 = icmp uge i64 4, %t23
  br i1 %t21, label %b4, label %b4
b4:
  ret void
}
define internal void @g88(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 256
  store i32 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 256
  store i32 %t4, ptr %s2
  store i64 0, ptr %i
  store i32 256, ptr %j
  %m0 = alloca i16
  store i16 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t6 = trunc i32 %a to i16
  %t7 = trunc i16 %t6 to i8
  %t5 = icmp eq i8 %t7, 0
  br i1 %t5, label %b4, label %b1
b1:
  call void @use()
  br label %b4
b2:
  store i64 1, ptr %i
  call void @use()
  %t9 = load i64, ptr %i
  %t10 = add i64 %t9, 255
  store i64 %t10, ptr %i
  %t11 = trunc i64 %t10 to i16
  %t12 = load i16, ptr %m0
  %t8 = icmp sle i16 %t12, %t11
  br i1 %t8, label %b3, label %b6
b3:
  %t13 = load i32, ptr %j
  %t14 = sext i32 %t13 to i64
  %t15 = add i64 %t14, 255
  %t16 = trunc i64 %t15 to i32
  store i32 %t16, ptr %j
  ret void
b4:
  br label %b4
b5:
  call void @use()
  call void @use()
  ret void
b6:
  call void @use()
  ret void
}
define void @f88(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 1, ptr %i
  %m0 = alloca i64
  store i64 255, ptr %m0
  %m1 = alloca i16
  store i16 2, ptr %m1
  br label %b0
b0:
  %t3 = load i32, ptr %i
  %t4 = add i32 %t3, 2
  store i32 %t4, ptr %i
  call void @use()
  br label %b2
b1:
  call void @use()
  call void @use()
  %t7 = call i32 @input()
  %t6 = icmp slt i32 %t7, 1
  br i1 %t6, label %b1, label %b2
b2:
  call void @use()
  %t5 = icmp sge i32 %a, 3
  br i1 %t5, label %b1, label %b3
b3:
  call void @use()
  call void @g88(i32 3, i32 0)
  ret void
}
define internal void @g89(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i32
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  store i16 -1, ptr %i
  store i32 0, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i8
  store i8 0, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  %t2 = load i16, ptr %i
  %t4 = load i8, ptr %k
  %t5 = load i64, ptr %m1
  %t6 = trunc i64 %t5 to i8
  %t3 = icmp slt i8 %t4, %t6
  br i1 %t3, label %b2, label %b2
b1:
  %t11 = load i16, ptr %i
  %t12 = load i32, ptr %j
  %t13 = trunc i32 %t12 to i8
  %t14 = add i8 %t13, 1
  %t15 = zext i8 %t14 to i32
  store i32 %t15, ptr %j
  br label %b2
b2:
  br label %b3
b3:
  %t7 = load i16, ptr %i
  %t8 = sext i16 %t7 to i64
  %t9 = add i64 %t8, 3
  %t10 = trunc i64 %t9 to i16
  store i16 %t10, ptr %i
  ret void
}
define void @f89(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 255, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i16
  store i16 2, ptr %m0
  br label %b0
b0:
  %t3 = load i32, ptr %i
  %t4 = add i32 %t3, 1
  store i32 %t4, ptr %i
  %t6 = load i32, ptr %j
  %t7 = trunc i32 %t6 to i8
  %t8 = sext i8 %t7 to i16
  %t9 = zext i16 %t8 to i32
  %t5 = icmp ult i32 %t9, 255
  br i1 %t5, label %b4, label %b3
b1:
  ret void
b2:
  call void @use()
  store i32 0, ptr %j
  %t14 = call i32 @input()
  %t13 = icmp slt i32 %t14, 2
  br i1 %t13, label %b3, label %b4
b3:
  call void @use()
  %t10 = icmp ugt i32 %a, 2
  br i1 %t10, label %b1, label %b4
b4:
  %t12 = load i32, ptr %j
  %t11 = icmp uge i32 %t12, 257
  br i1 %t11, label %b2, label %b5
b5:
  ret void
}
define void @f90(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 -1, ptr %i
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i16
  store i16 257, ptr %m1
  br label %b0
b0:
  call void @use()
  call void @use()
  call void @use()
  %t4 = load i32, ptr %i
  %t5 = trunc i32 %t4 to i8
  %t6 = add i8 %t5, 1
  %t7 = sext i8 %t6 to i32
  store i32 %t7, ptr %i
  %t8 = sext i32 %t7 to i64
  %t3 = icmp eq i64 %t8, 255
  br i1 %t3, label %b3, label %b4
b1:
  %t20 = trunc i32 %b to i16
  %t21 = zext i16 %t20 to i64
  %t19 = icmp uge i64 %t21, 1
  br i1 %t19, label %b2, label %b5
b2:
  br label %b1
b3:
  call void @use()
  %t10 = load i32, ptr %i
  %t11 = zext i32 %t10 to i64
  %t12 = trunc i64 %t11 to i16
  %t13 = sext i16 %t12 to i32
  %t9 = icmp uge i32 %t13, -1
  br i1 %t9, label %b5, label %b1
b4:
  call void @use()
  %t15 = load i32, ptr %i
  %t16 = trunc i32 %t15 to i8
  %t17 = load i16, ptr %m1
  %t18 = trunc i16 %t17 to i8
  %t14 = icmp slt i8 %t16, %t18
  br i1 %t14, label %b5, label %b5
b5:
  call void @use()
  call void @use()
  ret void
}
define void @f91(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 0
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i64 0, ptr %i
  store i32 256, ptr %j
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i16
  store i16 255, ptr %m1
  br label %b0
b0:
  %t7 = load i32, ptr %j
  %t8 = load i64, ptr %i
  %t9 = trunc i64 %t8 to i8
  %t10 = add i8 %t9, 3
  %t11 = sext i8 %t10 to i64
  store i64 %t11, ptr %i
  br label %b4
b1:
  %t12 = load i64, ptr %i
  %t14 = load i32, ptr %a.addr, align 1
  %t15 = sext i32 %t14 to i64
  %t13 = icmp sle i64 %t15, 0
  br i1 %t13, label %b6, label %b3
b2:
  call void @use()
  br label %b6
b3:
  %t16 = load i32, ptr %j
  %t17 = add i32 %t16, 1
  store i32 %t17, ptr %j
  call void @use()
  br label %b1
b4:
  store i64 0, ptr %i
  br label %b5
b5:
  br label %b4
b6:
  call void @use()
  ret void
}
define internal void @g92(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 127
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 127
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i8 0, ptr %i
  store i8 2, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i32
  store i32 3, ptr %m0
  %m1 = alloca i8
  store i8 3, ptr %m1
  br label %b0
b0:
  %t7 = load i8, ptr %j
  %t8 = add i8 %t7, 1
  store i8 %t8, ptr %j
  br label %b5
b1:
  store i8 0, ptr %j
  %t10 = load i8, ptr %i
  %t9 = icmp ugt i8 %t10, 3
  br i1 %t9, label %b3, label %b5
b2:
  %t11 = load i32, ptr %k
  %t12 = trunc i32 %t11 to i8
  %t13 = add i8 %t12, -1
  %t14 = zext i8 %t13 to i32
  store i32 %t14, ptr %k
  %t15 = load i8, ptr %i
  %t16 = add i8 %t15, 1
  store i8 %t16, ptr %i
  %t17 = icmp ult i32 %b, 127
  br i1 %t17, label %b5, label %b5
b3:
  %t19 = load i8, ptr %j
  %t18 = icmp sgt i8 %t19, -1
  br i1 %t18, label %b3, label %b5
b4:
  call void @use()
  %t21 = load i32, ptr %k
  %t22 = load i32, ptr %m0
  %t20 = icmp uge i32 %t21, %t22
  br i1 %t20, label %b2, label %b5
b5:
  ret void
}
define void @f92(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i16 0, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i16
  store i16 257, ptr %m1
  br label %b0
b0:
  %t3 = load i16, ptr %i
  %t4 = add i16 %t3, 256
  store i16 %t4, ptr %i
  call void @use()
  %t6 = load i16, ptr %i
  %t5 = icmp eq i16 1, %t6
  br i1 %t5, label %b3, label %b1
b1:
  %t8 = load i16, ptr %i
  %t9 = load i8, ptr %m0
  %t10 = sext i8 %t9 to i16
  %t7 = icmp ule i16 %t10, %t8
  br i1 %t7, label %b2, label %b3
b2:
  %t12 = load i16, ptr %i
  %t13 = trunc i16 %t12 to i8
  %t14 = sext i8 %t13 to i64
  %t15 = trunc i64 %t14 to i32
  %t16 = load i8, ptr %m0
  %t17 = sext i8 %t16 to i32
  %t11 = icmp ult i32 %t15, %t17
  br i1 %t11, label %b3, label %b3
b3:
  store i16 0, ptr %i
  ret void
}
define internal void @g93(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i32 254, ptr %i
  store i16 254, ptr %j
  %m0 = alloca i16
  store i16 1, ptr %m0
  br label %b0
b0:
  call void @use()
  call void @use()
  br label %b4
b1:
  store i32 0, ptr %i
  call void @use()
  call void @use()
  br label %b5
b2:
  call void @use()
  %t12 = icmp uge i32 %b, 256
  br i1 %t12, label %b3, label %b3
b3:
  %t13 = icmp uge i32 %b, 256
  br i1 %t13, label %b5, label %b5
b4:
  call void @use()
  %t5 = load i16, ptr %j
  %t6 = trunc i16 %t5 to i8
  %t7 = add i8 %t6, 1
  %t8 = zext i8 %t7 to i16
  store i16 %t8, ptr %j
  %t10 = load i16, ptr %j
  %t11 = zext i16 %t10 to i32
  %t9 = icmp ne i32 1, %t11
  br i1 %t9, label %b5, label %b5
b5:
  ret void
}
define void @f93(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %a, 127
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i32 2, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t8 = load i32, ptr %i
  %t9 = add i32 %t8, 1
  store i32 %t9, ptr %i
  %t10 = trunc i32 %t9 to i8
  %t7 = icmp ule i8 %t10, -2
  br i1 %t7, label %b1, label %b4
b1:
  %t12 = load i32, ptr %a.addr, align 1
  %t13 = sext i32 %t12 to i64
  %t14 = trunc i64 %t13 to i16
  %t15 = zext i16 %t14 to i64
  %t11 = icmp eq i64 %t15, 2
  br i1 %t11, label %b5, label %b4
b2:
  store i8 0, ptr %j
  %t21 = load i16, ptr %s2, align 1
  %t22 = sext i16 %t21 to i32
  %t23 = trunc i32 %t22 to i16
  %t24 = sext i16 %t23 to i32
  %t20 = icmp ugt i32 %t24, 256
  br i1 %t20, label %b4, label %b4
b3:
  store i32 0, ptr %i
  %t26 = load i8, ptr %j
  %t27 = zext i8 %t26 to i32
  %t28 = trunc i32 %t27 to i8
  %t25 = icmp ne i8 -1, %t28
  br i1 %t25, label %b4, label %b4
b4:
  call void @use()
  call void @use()
  %t17 = load i32, ptr %a.addr, align 1
  %t16 = icmp eq i32 %t17, 2
  br i1 %t16, label %b5, label %b5
b5:
  call void @use()
  call void @use()
  %t18 = load i8, ptr %j
  %t19 = add i8 %t18, 3
  store i8 %t19, ptr %j
  ret void
}
define void @f94(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i8 0, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  call void @use()
  %t5 = icmp ugt i32 %a, 128
  br i1 %t5, label %b4, label %b1
b1:
  call void @use()
  %t6 = load i8, ptr %i
  %t7 = add i8 %t6, 1
  store i8 %t7, ptr %i
  br label %b3
b2:
  call void @use()
  br label %b4
b3:
  call void @use()
  br label %b2
b4:
  ret void
}
define void @f95(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 256
  store i32 %t4, ptr %s2
  store i8 -1, ptr %i
  store i8 -1, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i32
  store i32 256, ptr %m0
  %m1 = alloca i8
  store i8 3, ptr %m1
  br label %b0
b0:
  br label %b1
b1:
  %t5 = load i32, ptr %k
  %t6 = add i32 %t5, 255
  store i32 %t6, ptr %k
  br label %b3
b2:
  %t15 = load i8, ptr %j
  %t17 = load i8, ptr %i
  %t18 = zext i8 %t17 to i32
  %t19 = trunc i32 %t18 to i16
  %t20 = sext i16 %t19 to i32
  %t16 = icmp ugt i32 %t20, 256
  br i1 %t16, label %b5, label %b6
b3:
  call void @use()
  br label %b5
b4:
  ret void
b5:
  %t7 = load i8, ptr %i
  %t8 = add i8 %t7, 1
  store i8 %t8, ptr %i
  call void @use()
  %t10 = load i8, ptr %i
  %t11 = zext i8 %t10 to i16
  %t12 = trunc i16 %t11 to i8
  %t13 = sext i8 %t12 to i16
  %t9 = icmp uge i16 3, %t13
  br i1 %t9, label %b7, label %b7
b6:
  %t22 = load i8, ptr %j
  %t23 = add i8 %t22, 3
  store i8 %t23, ptr %j
  %t24 = sext i8 %t23 to i64
  %t25 = trunc i64 %t24 to i8
  %t21 = icmp sle i8 %t25, 4
  br i1 %t21, label %b6, label %b5
b7:
  %t14 = load i8, ptr %j
  ret void
}
define void @f96(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 256
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 0
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i8 127, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i8
  store i8 -1, ptr %m1
  br label %b0
b0:
  %t6 = load i8, ptr %j
  %t7 = add i8 %t6, 0
  store i8 %t7, ptr %j
  %t8 = load i8, ptr %i
  %t9 = add i8 %t8, 1
  store i8 %t9, ptr %i
  %t11 = load i8, ptr %j
  %t12 = zext i8 %t11 to i32
  %t13 = zext i32 %t12 to i64
  %t10 = icmp ne i64 %t13, 0
  br i1 %t10, label %b1, label %b2
b1:
  call void @use()
  store i8 1, ptr %i
  %t15 = load i8, ptr %i
  %t16 = sext i8 %t15 to i32
  %t17 = trunc i32 %t16 to i16
  %t18 = trunc i16 %t17 to i8
  %t14 = icmp ugt i8 -2, %t18
  br i1 %t14, label %b2, label %b5
b2:
  %t20 = load i8, ptr %s2, align 1
  %t19 = icmp sgt i8 %t20, 0
  br i1 %t19, label %b4, label %b4
b3:
  %t23 = load i8, ptr %s2, align 1
  %t22 = icmp sgt i8 %t23, 0
  br i1 %t22, label %b5, label %b5
b4:
  %t21 = load i8, ptr %j
  br label %b1
b5:
  store i8 0, ptr %j
  br label %b4
b6:
  ret void
}
define void @f97(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i8 -2, ptr %i
  %m0 = alloca i32
  store i32 1, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  br label %b1
b1:
  call void @use()
  call void @use()
  br label %b4
b2:
  br label %b1
b3:
  %t8 = load i8, ptr %i
  %t9 = sext i8 %t8 to i32
  %t7 = icmp sle i32 3, %t9
  br i1 %t7, label %b2, label %b5
b4:
  %t5 = load i8, ptr %i
  %t6 = add i8 %t5, 1
  store i8 %t6, ptr %i
  call void @use()
  br label %b7
b5:
  call void @use()
  call void @use()
  br label %b1
b6:
  %t11 = call i32 @input()
  %t10 = icmp slt i32 %t11, 3
  br i1 %t10, label %b7, label %b7
b7:
  call void @use()
  ret void
}
define void @f98(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 1
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 127
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i8 0, ptr %i
  store i32 127, ptr %j
  %m0 = alloca i16
  store i16 1, ptr %m0
  %m1 = alloca i64
  store i64 256, ptr %m1
  br label %b0
b0:
  call void @use()
  %t7 = load i16, ptr %s1, align 1
  %t8 = sext i16 %t7 to i64
  %t6 = icmp ult i64 %t8, 3
  br i1 %t6, label %b1, label %b2
b1:
  call void @use()
  br label %b1
b2:
  call void @use()
  call void @use()
  %t9 = load i32, ptr %j
  %t10 = add i32 %t9, 1
  store i32 %t10, ptr %j
  ret void
}
define void @f99(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  store i8 2, ptr %i
  store i16 256, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i16
  store i16 3, ptr %m1
  br label %b0
b0:
  %t2 = load i16, ptr %j
  %t3 = add i16 %t2, 1
  store i16 %t3, ptr %j
  br label %b7
b1:
  %t6 = load i8, ptr %k
  %t7 = add i8 %t6, 3
  store i8 %t7, ptr %k
  %t8 = zext i8 %t7 to i64
  %t9 = trunc i64 %t8 to i32
  %t10 = sext i32 %t9 to i64
  %t5 = icmp slt i64 %t10, 1
  br i1 %t5, label %b2, label %b7
b2:
  store i16 2, ptr %j
  %t11 = load i16, ptr %j
  %t13 = trunc i32 %a to i8
  %t12 = icmp sgt i8 %t13, 0
  br i1 %t12, label %b1, label %b3
b3:
  store i8 1, ptr %i
  br label %b6
b4:
  %t15 = load i8, ptr %i
  %t16 = sext i8 %t15 to i32
  %t14 = icmp slt i32 %t16, 255
  br i1 %t14, label %b6, label %b1
b5:
  call void @use()
  br label %b2
b6:
  %t17 = load i8, ptr %i
  %t18 = add i8 %t17, 0
  store i8 %t18, ptr %i
  call void @use()
  %t20 = load i16, ptr %j
  %t21 = sext i16 %t20 to i64
  %t22 = trunc i64 %t21 to i8
  %t19 = icmp ule i8 2, %t22
  br i1 %t19, label %b7, label %b7
b7:
  %t4 = load i16, ptr %j
  ret void
}
define void @f100(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %b, 255
  store i32 %t5, ptr %s2
  store i32 2, ptr %i
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  %t6 = load i32, ptr %i
  %t7 = trunc i32 %t6 to i8
  %t8 = add i8 %t7, 3
  %t9 = sext i8 %t8 to i32
  store i32 %t9, ptr %i
  br label %b7
b1:
  call void @use()
  ret void
b2:
  %t11 = load i8, ptr %s1, align 1
  %t12 = zext i8 %t11 to i32
  %t13 = trunc i32 %t12 to i8
  %t10 = icmp sgt i8 %t13, -128
  br i1 %t10, label %b4, label %b5
b3:
  %t15 = load i32, ptr %i
  %t16 = trunc i32 %t15 to i8
  %t14 = icmp eq i8 %t16, 1
  br i1 %t14, label %b4, label %b6
b4:
  %t18 = load i32, ptr %i
  %t19 = load i8, ptr %m0
  %t20 = sext i8 %t19 to i32
  %t17 = icmp sgt i32 %t18, %t20
  br i1 %t17, label %b6, label %b5
b5:
  call void @use()
  %t22 = call i32 @input()
  %t21 = icmp slt i32 %t22, 2
  br i1 %t21, label %b3, label %b5
b6:
  call void @use()
  br label %b7
b7:
  call void @use()
  ret void
}
define void @f101(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %a, 256
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i16 1, ptr %i
  store i8 -1, ptr %j
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i64
  store i64 2, ptr %m1
  br label %b0
b0:
  %t7 = load i8, ptr %j
  %t8 = zext i8 %t7 to i64
  %t9 = add i64 %t8, 3
  %t10 = trunc i64 %t9 to i8
  store i8 %t10, ptr %j
  %t12 = load i8, ptr %j
  %t11 = icmp sge i8 %t12, -2
  br i1 %t11, label %b1, label %b3
b1:
  %t13 = load i16, ptr %i
  %t14 = add i16 %t13, 255
  store i16 %t14, ptr %i
  %t16 = load i16, ptr %i
  %t17 = sext i16 %t16 to i64
  %t18 = trunc i64 %t17 to i8
  %t15 = icmp sle i8 %t18, -2
  br i1 %t15, label %b3, label %b3
b2:
  call void @use()
  br label %b2
b3:
  call void @use()
  call void @use()
  %t20 = load i32, ptr %a.addr, align 1
  %t19 = icmp sle i32 %t20, 0
  br i1 %t19, label %b4, label %b4
b4:
  call void @use()
  ret void
}
define internal void @g102(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i64 255, ptr %i
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  %t5 = load i64, ptr %i
  %t6 = load i64, ptr %i
  %t7 = trunc i64 %t6 to i8
  %t8 = add i8 %t7, 0
  %t9 = zext i8 %t8 to i64
  store i64 %t9, ptr %i
  %t11 = load i64, ptr %i
  %t10 = icmp uge i64 %t11, 0
  br i1 %t10, label %b1, label %b2
b1:
  %t13 = load i64, ptr %i
  %t14 = trunc i64 %t13 to i8
  %t15 = zext i8 %t14 to i32
  %t12 = icmp sge i32 -1, %t15
  br i1 %t12, label %b2, label %b2
b2:
  store i64 0, ptr %i
  ret void
}
define void @f102(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 0, ptr %i
  store i32 2, ptr %j
  %m0 = alloca i16
  store i16 3, ptr %m0
  %m1 = alloca i16
  store i16 255, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b1
b1:
  %t4 = load i32, ptr %j
  %t5 = add i32 %t4, 3
  store i32 %t5, ptr %j
  %t6 = trunc i32 %t5 to i16
  %t7 = load i16, ptr %m0
  %t3 = icmp sgt i16 %t6, %t7
  br i1 %t3, label %b2, label %b3
b2:
  %t8 = load i32, ptr %i
  %t9 = load i32, ptr %i
  %t10 = add i32 %t9, 255
  store i32 %t10, ptr %i
  call void @use()
  br label %b4
b3:
  store i32 1, ptr %i
  br label %b4
b4:
  call void @g102(i32 255, i32 1)
  call void @use()
  store i32 2, ptr %i
  %t12 = load i32, ptr %i
  %t13 = trunc i32 %t12 to i8
  %t11 = icmp sgt i8 %t13, 2
  br i1 %t11, label %b5, label %b5
b5:
  call void @use()
  store i32 1, ptr %i
  br label %b1
b6:
  call void @use()
  ret void
}
define internal void @g103(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %k = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  store i8 0, ptr %i
  store i32 1, ptr %j
  store i16 1, ptr %k
  %m0 = alloca i16
  store i16 3, ptr %m0
  br label %b0
b0:
  store i16 0, ptr %k
  %t3 = load i32, ptr %j
  %t4 = add i32 %t3, 255
  store i32 %t4, ptr %j
  %t5 = load i16, ptr %m0
  %t6 = sext i16 %t5 to i32
  %t2 = icmp sgt i32 %t4, %t6
  br i1 %t2, label %b4, label %b4
b1:
  %t8 = load i16, ptr %k
  %t9 = trunc i16 %t8 to i8
  %t10 = add i8 %t9, 1
  %t11 = sext i8 %t10 to i16
  store i16 %t11, ptr %k
  br label %b3
b2:
  call void @use()
  br label %b1
b3:
  br label %b3
b4:
  call void @use()
  %t7 = load i32, ptr %j
  call void @use()
  ret void
}
define void @f103(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 -1, ptr %i
  %m0 = alloca i16
  store i16 2, ptr %m0
  %m1 = alloca i32
  store i32 3, ptr %m1
  br label %b0
b0:
  %t3 = load i32, ptr %i
  %t4 = load i32, ptr %i
  %t5 = add i32 %t4, 3
  store i32 %t5, ptr %i
  %t7 = load i8, ptr %s0, align 1
  %t8 = sext i8 %t7 to i16
  %t9 = zext i16 %t8 to i64
  %t10 = trunc i64 %t9 to i8
  %t6 = icmp ule i8 %t10, 3
  br i1 %t6, label %b2, label %b2
b1:
  store i32 0, ptr %i
  call void @use()
  %t19 = load i8, ptr %s0, align 1
  %t20 = sext i8 %t19 to i16
  %t18 = icmp ugt i16 %t20, 127
  br i1 %t18, label %b4, label %b4
b2:
  call void @use()
  %t12 = load i8, ptr %s0, align 1
  %t13 = sext i8 %t12 to i16
  %t14 = zext i16 %t13 to i64
  %t15 = trunc i64 %t14 to i8
  %t11 = icmp ule i8 %t15, 3
  br i1 %t11, label %b4, label %b2
b3:
  call void @g103(i32 %b, i32 2)
  call void @use()
  %t22 = load i32, ptr %i
  %t21 = icmp sge i32 %t22, 3
  br i1 %t21, label %b4, label %b4
b4:
  %t16 = load i32, ptr %i
  call void @use()
  %t17 = load i32, ptr %i
  ret void
}
define void @f104(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i32 255, ptr %i
  store i32 255, ptr %j
  %m0 = alloca i16
  store i16 255, ptr %m0
  %m1 = alloca i32
  store i32 257, ptr %m1
  br label %b0
b0:
  %t5 = load i32, ptr %j
  %t6 = trunc i32 %t5 to i8
  %t7 = add i8 %t6, 1
  %t8 = sext i8 %t7 to i32
  store i32 %t8, ptr %j
  %t10 = load i32, ptr %i
  %t11 = trunc i32 %t10 to i8
  %t12 = zext i8 %t11 to i16
  %t13 = trunc i16 %t12 to i8
  %t9 = icmp ult i8 %t13, -1
  br i1 %t9, label %b1, label %b2
b1:
  %t15 = load i32, ptr %j
  %t16 = load i32, ptr %m1
  %t14 = icmp ugt i32 %t16, %t15
  br i1 %t14, label %b3, label %b3
b2:
  %t18 = load i32, ptr %j
  %t19 = trunc i32 %t18 to i8
  %t20 = sext i8 %t19 to i64
  %t21 = load i32, ptr %m1
  %t22 = sext i32 %t21 to i64
  %t17 = icmp eq i64 %t22, %t20
  br i1 %t17, label %b3, label %b1
b3:
  ret void
}
define internal void @g105(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %k = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 127
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i8 -1, ptr %i
  store i32 127, ptr %j
  store i64 254, ptr %k
  %m0 = alloca i32
  store i32 256, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  %t7 = load i32, ptr %j
  %t8 = sext i32 %t7 to i64
  %t9 = add i64 %t8, 256
  %t10 = trunc i64 %t9 to i32
  store i32 %t10, ptr %j
  store i64 0, ptr %k
  %t12 = load i64, ptr %k
  %t13 = trunc i64 %t12 to i32
  %t14 = load i16, ptr %m1
  %t15 = sext i16 %t14 to i32
  %t11 = icmp eq i32 %t13, %t15
  br i1 %t11, label %b3, label %b5
b1:
  %t19 = load i8, ptr %i
  %t18 = icmp ugt i8 %t19, 2
  br i1 %t18, label %b3, label %b2
b2:
  %t21 = call i32 @input()
  %t20 = icmp slt i32 %t21, 2
  br i1 %t20, label %b6, label %b6
b3:
  br label %b4
b4:
  %t17 = call i32 @input()
  %t16 = icmp slt i32 %t17, 2
  br i1 %t16, label %b1, label %b6
b5:
  br label %b6
b6:
  ret void
}
define void @f105(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 0, ptr %i
  store i32 1, ptr %j
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i16
  store i16 257, ptr %m1
  br label %b0
b0:
  %t3 = load i32, ptr %i
  %t4 = add i32 %t3, 256
  store i32 %t4, ptr %i
  %t6 = call i32 @input()
  %t5 = icmp slt i32 %t6, 1
  br i1 %t5, label %b2, label %b5
b1:
  call void @use()
  call void @use()
  %t15 = load i32, ptr %i
  %t14 = icmp slt i32 %t15, 2
  br i1 %t14, label %b3, label %b3
b2:
  call void @g105(i32 0, i32 2)
  %t7 = load i32, ptr %i
  call void @use()
  %t9 = load i32, ptr %j
  %t10 = trunc i32 %t9 to i16
  %t11 = trunc i16 %t10 to i8
  %t8 = icmp uge i8 0, %t11
  br i1 %t8, label %b4, label %b4
b3:
  %t17 = trunc i32 %a to i8
  %t18 = zext i8 %t17 to i64
  %t19 = trunc i64 %t18 to i16
  %t16 = icmp sle i16 %t19, 127
  br i1 %t16, label %b5, label %b5
b4:
  br label %b2
b5:
  %t12 = load i32, ptr %j
  %t13 = add i32 %t12, 1
  store i32 %t13, ptr %j
  ret void
}
define void @f106(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i64 -1, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i64
  store i64 256, ptr %m1
  br label %b0
b0:
  store i8 1, ptr %j
  %t3 = load i64, ptr %i
  %t5 = load i8, ptr %s0, align 1
  %t6 = sext i8 %t5 to i32
  %t4 = icmp ugt i32 %t6, 255
  br i1 %t4, label %b3, label %b4
b1:
  call void @use()
  store i64 0, ptr %i
  %t19 = load i8, ptr %j
  %t20 = load i64, ptr %m0
  %t21 = trunc i64 %t20 to i8
  %t18 = icmp sge i8 %t21, %t19
  br i1 %t18, label %b2, label %b1
b2:
  br label %b2
b3:
  %t7 = load i64, ptr %i
  %t8 = trunc i64 %t7 to i8
  %t9 = add i8 %t8, 1
  %t10 = sext i8 %t9 to i64
  store i64 %t10, ptr %i
  %t11 = load i8, ptr %j
  %t12 = add i8 %t11, 0
  store i8 %t12, ptr %j
  %t14 = load i8, ptr %s0, align 1
  %t15 = zext i8 %t14 to i16
  %t16 = zext i16 %t15 to i32
  %t17 = trunc i32 %t16 to i8
  %t13 = icmp ugt i8 %t17, -1
  br i1 %t13, label %b2, label %b2
b4:
  call void @use()
  call void @use()
  ret void
}
define void @f107(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 0
  store i32 %t3, ptr %s1
  store i64 255, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i16
  store i16 256, ptr %m0
  br label %b0
b0:
  %t4 = load i32, ptr %j
  %t5 = zext i32 %t4 to i64
  %t6 = add i64 %t5, 3
  %t7 = trunc i64 %t6 to i32
  store i32 %t7, ptr %j
  store i32 1, ptr %j
  call void @use()
  br label %b2
b1:
  br label %b3
b2:
  %t8 = load i64, ptr %i
  %t9 = trunc i64 %t8 to i32
  %t10 = add i32 %t9, 1
  %t11 = zext i32 %t10 to i64
  store i64 %t11, ptr %i
  %t12 = load i64, ptr %i
  %t13 = trunc i64 %t12 to i8
  %t14 = add i8 %t13, 1
  %t15 = zext i8 %t14 to i64
  store i64 %t15, ptr %i
  %t17 = call i32 @input()
  %t16 = icmp slt i32 %t17, 3
  br i1 %t16, label %b5, label %b5
b3:
  call void @use()
  %t24 = load i32, ptr %s1, align 1
  %t25 = trunc i32 %t24 to i16
  %t26 = zext i16 %t25 to i64
  %t23 = icmp ult i64 %t26, 2
  br i1 %t23, label %b5, label %b4
b4:
  %t28 = load i32, ptr %j
  %t29 = sext i32 %t28 to i64
  %t30 = load i16, ptr %m0
  %t31 = zext i16 %t30 to i64
  %t27 = icmp sle i64 %t29, %t31
  br i1 %t27, label %b4, label %b6
b5:
  br label %b6
b6:
  %t18 = load i32, ptr %j
  %t19 = load i64, ptr %i
  %t20 = trunc i64 %t19 to i32
  %t21 = add i32 %t20, 256
  %t22 = sext i32 %t21 to i64
  store i64 %t22, ptr %i
  ret void
}
define void @f108(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 0, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i8
  store i8 3, ptr %m0
  br label %b0
b0:
  %t3 = load i8, ptr %j
  %t4 = add i8 %t3, 1
  store i8 %t4, ptr %j
  br label %b3
b1:
  %t10 = trunc i32 %b to i8
  %t9 = icmp sgt i8 %t10, 1
  br i1 %t9, label %b5, label %b4
b2:
  call void @use()
  call void @use()
  %t12 = call i32 @input()
  %t11 = icmp slt i32 %t12, 3
  br i1 %t11, label %b4, label %b5
b3:
  call void @use()
  %t5 = load i32, ptr %i
  %t6 = add i32 %t5, 256
  store i32 %t6, ptr %i
  %t8 = load i32, ptr %i
  %t7 = icmp sgt i32 0, %t8
  br i1 %t7, label %b5, label %b3
b4:
  call void @use()
  %t13 = load i32, ptr %i
  call void @use()
  br label %b3
b5:
  call void @use()
  ret void
}
define internal void @g109(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  store i32 254, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i32
  store i32 1, ptr %m0
  %m1 = alloca i16
  store i16 256, ptr %m1
  br label %b0
b0:
  store i32 0, ptr %i
  br label %b2
b1:
  store i32 2, ptr %i
  store i8 0, ptr %j
  ret void
b2:
  %t2 = load i32, ptr %i
  %t3 = add i32 %t2, 1
  store i32 %t3, ptr %i
  %t4 = load i8, ptr %j
  %t5 = sext i8 %t4 to i32
  %t6 = add i32 %t5, 1
  %t7 = trunc i32 %t6 to i8
  store i8 %t7, ptr %j
  call void @use()
  %t9 = load i32, ptr %i
  %t10 = trunc i32 %t9 to i16
  %t11 = sext i16 %t10 to i64
  %t12 = trunc i64 %t11 to i32
  %t8 = icmp sgt i32 255, %t12
  br i1 %t8, label %b3, label %b1
b3:
  %t14 = load i32, ptr %i
  %t13 = icmp ugt i32 2, %t14
  br i1 %t13, label %b6, label %b1
b4:
  %t19 = load i32, ptr %i
  %t20 = sext i32 %t19 to i64
  %t21 = load i32, ptr %m0
  %t22 = zext i32 %t21 to i64
  %t18 = icmp slt i64 %t20, %t22
  br i1 %t18, label %b5, label %b6
b5:
  %t24 = load i32, ptr %i
  %t25 = trunc i32 %t24 to i16
  %t26 = zext i16 %t25 to i64
  %t27 = load i16, ptr %m1
  %t28 = zext i16 %t27 to i64
  %t23 = icmp eq i64 %t26, %t28
  br i1 %t23, label %b4, label %b6
b6:
  call void @use()
  %t16 = load i32, ptr %i
  %t17 = sext i32 %t16 to i64
  %t15 = icmp sgt i64 2, %t17
  br i1 %t15, label %b7, label %b7
b7:
  call void @use()
  call void @use()
  ret void
}
define void @f109(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 0
  store i32 %t2, ptr %s1
  store i64 1, ptr %i
  store i32 127, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  call void @g109(i32 255, i32 0)
  %t3 = load i64, ptr %i
  %t4 = add i64 %t3, 1
  store i64 %t4, ptr %i
  br label %b1
b1:
  %t6 = load i64, ptr %i
  %t7 = trunc i64 %t6 to i8
  %t8 = sext i8 %t7 to i32
  %t9 = sext i32 %t8 to i64
  %t5 = icmp uge i64 %t9, 256
  br i1 %t5, label %b2, label %b2
b2:
  store i64 0, ptr %i
  br label %b1
b3:
  call void @use()
  br label %b2
b4:
  call void @g109(i32 0, i32 %b)
  ret void
}
define void @f110(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 -1, ptr %i
  %m0 = alloca i32
  store i32 1, ptr %m0
  br label %b0
b0:
  call void @use()
  %t4 = load i32, ptr %i
  %t5 = sext i32 %t4 to i64
  %t6 = trunc i64 %t5 to i16
  %t3 = icmp sge i16 %t6, 255
  br i1 %t3, label %b4, label %b4
b1:
  %t14 = load i32, ptr %i
  call void @use()
  %t16 = load i32, ptr %i
  %t17 = trunc i32 %t16 to i8
  %t15 = icmp ne i8 %t17, 0
  br i1 %t15, label %b3, label %b5
b2:
  store i32 0, ptr %i
  %t23 = trunc i32 %b to i16
  %t24 = zext i16 %t23 to i64
  %t22 = icmp sge i64 %t24, 3
  br i1 %t22, label %b4, label %b3
b3:
  call void @use()
  store i32 0, ptr %i
  call void @use()
  %t19 = load i32, ptr %i
  %t20 = trunc i32 %t19 to i8
  %t18 = icmp eq i8 %t20, 2
  br i1 %t18, label %b5, label %b4
b4:
  %t8 = load i32, ptr %i
  %t9 = sext i32 %t8 to i64
  %t10 = add i64 %t9, 1
  %t11 = trunc i64 %t10 to i32
  store i32 %t11, ptr %i
  %t12 = zext i32 %t11 to i64
  %t13 = trunc i64 %t12 to i32
  %t7 = icmp ugt i32 %t13, 257
  br i1 %t7, label %b3, label %b1
b5:
  %t21 = load i32, ptr %i
  ret void
}
define void @f111(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i64
  %k = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i16 254, ptr %i
  store i64 255, ptr %j
  store i8 1, ptr %k
  %m0 = alloca i64
  store i64 255, ptr %m0
  br label %b0
b0:
  %t6 = load i8, ptr %s0, align 1
  %t5 = icmp sge i8 %t6, 0
  br i1 %t5, label %b6, label %b5
b1:
  call void @use()
  call void @use()
  %t13 = load i64, ptr %j
  %t14 = trunc i64 %t13 to i16
  %t15 = sext i16 %t14 to i64
  %t12 = icmp eq i64 %t15, 4
  br i1 %t12, label %b4, label %b6
b2:
  %t16 = load i16, ptr %i
  %t17 = load i16, ptr %i
  %t18 = add i16 %t17, 1
  store i16 %t18, ptr %i
  %t20 = load i16, ptr %i
  %t21 = zext i16 %t20 to i64
  %t22 = trunc i64 %t21 to i32
  %t19 = icmp ugt i32 %t22, 4
  br i1 %t19, label %b5, label %b4
b3:
  %t24 = call i32 @input()
  %t23 = icmp slt i32 %t24, 3
  br i1 %t23, label %b6, label %b5
b4:
  br label %b5
b5:
  %t8 = load i64, ptr %j
  %t9 = load i64, ptr %m0
  %t7 = icmp sle i64 %t8, %t9
  br i1 %t7, label %b6, label %b6
b6:
  %t10 = load i8, ptr %k
  %t11 = add i8 %t10, 1
  store i8 %t11, ptr %k
  ret void
}
define internal void @g112(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i8 0, ptr %i
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  %t3 = load i8, ptr %i
  %t4 = zext i8 %t3 to i64
  %t5 = add i64 %t4, 3
  %t6 = trunc i64 %t5 to i8
  store i8 %t6, ptr %i
  store i8 0, ptr %i
  %t8 = call i32 @input()
  %t7 = icmp slt i32 %t8, 2
  br i1 %t7, label %b1, label %b1
b1:
  %t9 = load i8, ptr %i
  %t11 = load i32, ptr %a.addr, align 1
  %t10 = icmp ne i32 %t11, 255
  br i1 %t10, label %b1, label %b2
b2:
  call void @use()
  ret void
}
define void @f112(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  store i32 254, ptr %i
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i16
  store i16 255, ptr %m1
  br label %b0
b0:
  br label %b3
b1:
  call void @use()
  %t5 = load i32, ptr %i
  %t4 = icmp ule i32 %t5, 257
  br i1 %t4, label %b2, label %b3
b2:
  %t7 = load i32, ptr %i
  %t6 = icmp eq i32 4, %t7
  br i1 %t6, label %b3, label %b3
b3:
  %t2 = load i32, ptr %i
  %t3 = add i32 %t2, 1
  store i32 %t3, ptr %i
  ret void
}
define internal void @g113(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 255
  store i32 %t3, ptr %s1
  store i32 -1, ptr %i
  %m0 = alloca i64
  store i64 3, ptr %m0
  br label %b0
b0:
  call void @use()
  call void @use()
  %t5 = load i32, ptr %i
  %t6 = add i32 %t5, 1
  store i32 %t6, ptr %i
  %t7 = trunc i32 %t6 to i8
  %t8 = sext i8 %t7 to i16
  %t9 = trunc i16 %t8 to i8
  %t4 = icmp ule i8 %t9, -1
  br i1 %t4, label %b1, label %b1
b1:
  store i32 2, ptr %i
  %t11 = load i32, ptr %i
  %t12 = trunc i32 %t11 to i8
  %t10 = icmp slt i8 %t12, 2
  br i1 %t10, label %b6, label %b6
b2:
  %t16 = load i32, ptr %i
  %t17 = load i32, ptr %i
  br label %b2
b3:
  %t18 = load i32, ptr %i
  %t19 = add i32 %t18, 2
  store i32 %t19, ptr %i
  %t21 = load i16, ptr %s0, align 1
  %t22 = zext i16 %t21 to i32
  %t20 = icmp ule i32 %t22, 1
  br i1 %t20, label %b6, label %b3
b4:
  %t24 = load i16, ptr %s0, align 1
  %t25 = trunc i16 %t24 to i8
  %t23 = icmp uge i8 %t25, -128
  br i1 %t23, label %b6, label %b6
b5:
  %t27 = load i32, ptr %i
  %t28 = trunc i32 %t27 to i8
  %t29 = sext i8 %t28 to i16
  %t26 = icmp ult i16 %t29, 2
  br i1 %t26, label %b3, label %b6
b6:
  call void @use()
  store i32 2, ptr %i
  %t14 = load i16, ptr %s0, align 1
  %t15 = zext i16 %t14 to i32
  %t13 = icmp ule i32 %t15, 1
  br i1 %t13, label %b7, label %b7
b7:
  ret void
}
define void @f113(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %b, 1
  store i32 %t5, ptr %s2
  store i32 -1, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i16
  store i16 1, ptr %m0
  %m1 = alloca i32
  store i32 3, ptr %m1
  br label %b0
b0:
  store i8 1, ptr %j
  store i8 0, ptr %j
  %t7 = call i32 @input()
  %t6 = icmp slt i32 %t7, 2
  br i1 %t6, label %b1, label %b1
b1:
  %t8 = load i32, ptr %i
  %t9 = sext i32 %t8 to i64
  %t10 = add i64 %t9, 255
  %t11 = trunc i64 %t10 to i32
  store i32 %t11, ptr %i
  br label %b3
b2:
  %t12 = load i8, ptr %j
  %t13 = load i8, ptr %j
  %t14 = zext i8 %t13 to i64
  %t15 = add i64 %t14, 1
  %t16 = trunc i64 %t15 to i8
  store i8 %t16, ptr %j
  %t18 = load i8, ptr %j
  %t19 = zext i8 %t18 to i16
  %t20 = zext i16 %t19 to i64
  %t17 = icmp ugt i64 %t20, 1
  br i1 %t17, label %b3, label %b3
b3:
  call void @use()
  ret void
}
define void @f114(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 127
  store i32 %t3, ptr %s1
  store i32 -1, ptr %i
  store i8 1, ptr %j
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i32
  store i32 256, ptr %m1
  br label %b0
b0:
  call void @use()
  call void @use()
  br label %b2
b1:
  store i8 0, ptr %j
  %t17 = load i8, ptr %j
  %t18 = sext i8 %t17 to i32
  %t16 = icmp ne i32 %t18, 3
  br i1 %t16, label %b4, label %b4
b2:
  %t5 = load i8, ptr %j
  %t6 = zext i8 %t5 to i64
  %t7 = trunc i64 %t6 to i16
  %t8 = sext i16 %t7 to i32
  %t4 = icmp sge i32 %t8, 2
  br i1 %t4, label %b3, label %b4
b3:
  %t9 = load i32, ptr %i
  %t10 = add i32 %t9, 1
  store i32 %t10, ptr %i
  %t12 = load i8, ptr %j
  %t13 = sext i8 %t12 to i32
  %t14 = add i32 %t13, 2
  %t15 = trunc i32 %t14 to i8
  store i8 %t15, ptr %j
  %t11 = icmp sgt i32 %t14, 2
  br i1 %t11, label %b4, label %b3
b4:
  store i32 2, ptr %i
  ret void
}
define void @f115(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i16 127, ptr %i
  %m0 = alloca i32
  store i32 256, ptr %m0
  br label %b0
b0:
  %t4 = load i16, ptr %i
  %t5 = add i16 %t4, 1
  store i16 %t5, ptr %i
  %t3 = icmp ule i16 254, %t5
  br i1 %t3, label %b3, label %b2
b1:
  %t11 = call i32 @input()
  %t10 = icmp slt i32 %t11, 1
  br i1 %t10, label %b2, label %b3
b2:
  call void @use()
  call void @use()
  %t7 = load i16, ptr %i
  %t8 = load i32, ptr %m0
  %t9 = trunc i32 %t8 to i16
  %t6 = icmp sle i16 %t7, %t9
  br i1 %t6, label %b3, label %b3
b3:
  call void @use()
  ret void
}
define void @f116(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i64 2, ptr %i
  %m0 = alloca i16
  store i16 256, ptr %m0
  br label %b0
b0:
  %t4 = load i16, ptr %s0, align 1
  %t5 = trunc i16 %t4 to i8
  %t6 = sext i8 %t5 to i16
  %t3 = icmp ule i16 %t6, 256
  br i1 %t3, label %b3, label %b4
b1:
  call void @use()
  call void @use()
  br label %b4
b2:
  %t10 = load i64, ptr %i
  %t11 = trunc i64 %t10 to i8
  %t12 = zext i8 %t11 to i32
  %t9 = icmp ule i32 %t12, 3
  br i1 %t9, label %b2, label %b2
b3:
  call void @use()
  store i64 1, ptr %i
  %t8 = call i32 @input()
  %t7 = icmp slt i32 %t8, 1
  br i1 %t7, label %b3, label %b1
b4:
  ret void
}
define void @f117(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i8 -1, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  %t3 = load i8, ptr %j
  %t4 = zext i8 %t3 to i32
  %t5 = add i32 %t4, 2
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %j
  %t7 = load i8, ptr %j
  call void @use()
  br label %b2
b1:
  call void @use()
  call void @use()
  br label %b2
b2:
  %t8 = load i8, ptr %i
  %t9 = add i8 %t8, 2
  store i8 %t9, ptr %i
  call void @use()
  br label %b1
b3:
  %t10 = load i8, ptr %j
  %t11 = add i8 %t10, 2
  store i8 %t11, ptr %j
  call void @use()
  ret void
}
define void @f118(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i16 254, ptr %i
  %m0 = alloca i64
  store i64 3, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  %t3 = load i16, ptr %i
  %t4 = sext i16 %t3 to i32
  %t5 = add i32 %t4, 1
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %i
  br label %b5
b1:
  store i16 0, ptr %i
  call void @use()
  %t11 = load i16, ptr %i
  %t12 = zext i16 %t11 to i64
  %t10 = icmp slt i64 %t12, 0
  br i1 %t10, label %b4, label %b2
b2:
  %t14 = load i16, ptr %i
  %t15 = sext i16 %t14 to i64
  %t16 = trunc i64 %t15 to i32
  %t17 = trunc i32 %t16 to i8
  %t18 = load i16, ptr %m1
  %t19 = trunc i16 %t18 to i8
  %t13 = icmp sgt i8 %t17, %t19
  br i1 %t13, label %b4, label %b6
b3:
  store i16 1, ptr %i
  br label %b5
b4:
  br label %b2
b5:
  %t7 = load i16, ptr %i
  %t9 = call i32 @input()
  %t8 = icmp slt i32 %t9, 3
  br i1 %t8, label %b6, label %b6
b6:
  store i16 2, ptr %i
  ret void
}
define internal void @g119(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 255
  store i32 %t3, ptr %s1
  store i64 -1, ptr %i
  store i8 -2, ptr %j
  %m0 = alloca i32
  store i32 256, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  store i8 1, ptr %j
  %t5 = load i8, ptr %j
  %t4 = icmp ne i8 2, %t5
  br i1 %t4, label %b2, label %b5
b1:
  %t9 = trunc i32 %a to i16
  %t10 = sext i16 %t9 to i32
  %t8 = icmp ult i32 %t10, 3
  br i1 %t8, label %b3, label %b4
b2:
  br label %b5
b3:
  call void @use()
  br label %b5
b4:
  store i8 0, ptr %j
  call void @use()
  %t12 = load i32, ptr %s1, align 1
  %t11 = icmp uge i32 %t12, 0
  br i1 %t11, label %b3, label %b5
b5:
  call void @use()
  call void @use()
  %t6 = load i8, ptr %j
  %t7 = add i8 %t6, 0
  store i8 %t7, ptr %j
  ret void
}
define void @f119(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  store i64 1, ptr %i
  store i32 255, ptr %j
  %m0 = alloca i16
  store i16 2, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  call void @use()
  call void @g119(i32 2, i32 2)
  br label %b2
b1:
  %t6 = load i32, ptr %j
  %t7 = zext i32 %t6 to i64
  %t8 = add i64 %t7, 1
  %t9 = trunc i64 %t8 to i32
  store i32 %t9, ptr %j
  call void @use()
  call void @g119(i32 %b, i32 1)
  %t11 = load i64, ptr %i
  %t12 = trunc i64 %t11 to i32
  %t10 = icmp sle i32 1, %t12
  br i1 %t10, label %b4, label %b6
b2:
  call void @g119(i32 1, i32 %a)
  call void @use()
  store i32 0, ptr %j
  br label %b5
b3:
  %t2 = load i64, ptr %i
  %t3 = add i64 %t2, 3
  store i64 %t3, ptr %i
  %t5 = trunc i32 %b to i16
  %t4 = icmp sgt i16 %t5, 256
  br i1 %t4, label %b5, label %b5
b4:
  call void @use()
  %t13 = load i64, ptr %i
  call void @use()
  br label %b4
b5:
  br label %b3
b6:
  ret void
}
define internal void @g120(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i32 256, ptr %i
  store i8 0, ptr %j
  store i32 256, ptr %k
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b4
b1:
  br label %b4
b2:
  call void @use()
  %t19 = load i32, ptr %k
  %t20 = trunc i32 %t19 to i8
  %t21 = add i8 %t20, -1
  %t22 = sext i8 %t21 to i32
  store i32 %t22, ptr %k
  %t24 = load i8, ptr %j
  %t25 = sext i8 %t24 to i16
  %t26 = sext i16 %t25 to i64
  %t23 = icmp slt i64 %t26, 255
  br i1 %t23, label %b4, label %b1
b3:
  store i8 1, ptr %j
  br label %b6
b4:
  call void @use()
  %t6 = load i32, ptr %i
  %t7 = trunc i32 %t6 to i8
  %t8 = add i8 %t7, 2
  %t9 = zext i8 %t8 to i32
  store i32 %t9, ptr %i
  %t10 = zext i8 %t8 to i16
  %t11 = zext i16 %t10 to i32
  %t12 = load i32, ptr %m0
  %t5 = icmp ugt i32 %t11, %t12
  br i1 %t5, label %b6, label %b5
b5:
  %t13 = load i8, ptr %j
  %t14 = add i8 %t13, -1
  store i8 %t14, ptr %j
  call void @use()
  %t16 = load i8, ptr %j
  %t17 = sext i8 %t16 to i64
  %t18 = trunc i64 %t17 to i8
  %t15 = icmp ule i8 %t18, 2
  br i1 %t15, label %b6, label %b5
b6:
  call void @use()
  ret void
}
define void @f120(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %a, 1
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i32 0, ptr %i
  %m0 = alloca i64
  store i64 257, ptr %m0
  br label %b0
b0:
  %t7 = load i32, ptr %i
  %t8 = load i32, ptr %i
  %t9 = zext i32 %t8 to i64
  %t10 = add i64 %t9, 1
  %t11 = trunc i64 %t10 to i32
  store i32 %t11, ptr %i
  %t13 = load i32, ptr %i
  %t14 = trunc i32 %t13 to i16
  %t15 = trunc i16 %t14 to i8
  %t16 = sext i8 %t15 to i16
  %t17 = load i64, ptr %m0
  %t18 = trunc i64 %t17 to i16
  %t12 = icmp ule i16 %t16, %t18
  br i1 %t12, label %b3, label %b2
b1:
  %t25 = sext i32 %a to i64
  %t24 = icmp slt i64 %t25, 127
  br i1 %t24, label %b3, label %b3
b2:
  %t20 = load i32, ptr %i
  %t21 = sext i32 %t20 to i64
  %t22 = trunc i64 %t21 to i16
  %t23 = sext i16 %t22 to i64
  %t19 = icmp ule i64 4, %t23
  br i1 %t19, label %b3, label %b1
b3:
  call void @use()
  call void @use()
  ret void
}
define internal void @g121(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %a, 256
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i32 0, ptr %i
  store i32 256, ptr %j
  store i16 1, ptr %k
  %m0 = alloca i32
  store i32 1, ptr %m0
  br label %b0
b0:
  call void @use()
  %t7 = load i32, ptr %i
  %t8 = add i32 %t7, 2
  store i32 %t8, ptr %i
  call void @use()
  %t10 = load i32, ptr %i
  %t9 = icmp ult i32 %t10, 3
  br i1 %t9, label %b5, label %b2
b1:
  %t37 = load i32, ptr %a.addr, align 1
  %t38 = trunc i32 %t37 to i8
  %t39 = zext i8 %t38 to i16
  %t36 = icmp ne i16 %t39, 2
  br i1 %t36, label %b6, label %b4
b2:
  store i32 1, ptr %i
  %t12 = load i16, ptr %k
  %t13 = zext i16 %t12 to i32
  %t11 = icmp ule i32 %t13, 3
  br i1 %t11, label %b5, label %b3
b3:
  call void @use()
  %t19 = load i32, ptr %j
  %t20 = trunc i32 %t19 to i16
  %t21 = load i32, ptr %m0
  %t22 = trunc i32 %t21 to i16
  %t18 = icmp slt i16 %t20, %t22
  br i1 %t18, label %b5, label %b4
b4:
  %t32 = load i32, ptr %i
  %t33 = zext i32 %t32 to i64
  %t34 = trunc i64 %t33 to i32
  %t35 = sext i32 %t34 to i64
  %t31 = icmp ugt i64 %t35, -1
  br i1 %t31, label %b4, label %b5
b5:
  call void @use()
  call void @use()
  %t14 = load i32, ptr %j
  %t15 = add i32 %t14, 255
  store i32 %t15, ptr %j
  %t17 = load i32, ptr %j
  %t16 = icmp ugt i32 1, %t17
  br i1 %t16, label %b5, label %b6
b6:
  %t23 = load i16, ptr %k
  %t24 = sext i16 %t23 to i32
  %t25 = add i32 %t24, 255
  %t26 = trunc i32 %t25 to i16
  store i16 %t26, ptr %k
  %t27 = load i32, ptr %i
  %t28 = trunc i32 %t27 to i8
  %t29 = add i8 %t28, 1
  %t30 = zext i8 %t29 to i32
  store i32 %t30, ptr %i
  ret void
}
define void @f121(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i8 0, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i8
  store i8 2, ptr %m0
  %m1 = alloca i64
  store i64 3, ptr %m1
  br label %b0
b0:
  call void @g121(i32 0, i32 %a)
  br label %b2
b1:
  %t8 = load i8, ptr %i
  %t9 = zext i8 %t8 to i16
  %t7 = icmp ne i16 %t9, 254
  br i1 %t7, label %b2, label %b2
b2:
  br label %b4
b3:
  %t10 = load i8, ptr %i
  %t11 = sext i8 %t10 to i64
  %t12 = add i64 %t11, 1
  %t13 = trunc i64 %t12 to i8
  store i8 %t13, ptr %i
  %t14 = load i8, ptr %j
  %t15 = add i8 %t14, 1
  store i8 %t15, ptr %j
  %t17 = trunc i32 %b to i8
  %t18 = zext i8 %t17 to i32
  %t16 = icmp slt i32 %t18, 0
  br i1 %t16, label %b5, label %b5
b4:
  %t3 = load i8, ptr %j
  %t5 = trunc i32 %b to i8
  %t6 = zext i8 %t5 to i32
  %t4 = icmp slt i32 %t6, 0
  br i1 %t4, label %b4, label %b2
b5:
  call void @use()
  ret void
}
define void @f122(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 256, ptr %i
  %m0 = alloca i8
  store i8 2, ptr %m0
  %m1 = alloca i64
  store i64 2, ptr %m1
  br label %b0
b0:
  call void @use()
  call void @use()
  %t4 = load i32, ptr %i
  %t5 = trunc i32 %t4 to i16
  %t6 = trunc i16 %t5 to i8
  %t3 = icmp ugt i8 %t6, -1
  br i1 %t3, label %b2, label %b1
b1:
  call void @use()
  %t7 = load i32, ptr %i
  br label %b2
b2:
  %t8 = load i32, ptr %i
  %t9 = trunc i32 %t8 to i8
  %t10 = add i8 %t9, 0
  %t11 = sext i8 %t10 to i32
  store i32 %t11, ptr %i
  call void @use()
  ret void
}
define internal void @g123(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 127
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 256
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i64 2, ptr %i
  %m0 = alloca i8
  store i8 0, ptr %m0
  br label %b0
b0:
  call void @use()
  %t6 = load i64, ptr %i
  %t8 = load i8, ptr %a.addr, align 1
  %t9 = sext i8 %t8 to i64
  %t10 = trunc i64 %t9 to i32
  %t7 = icmp uge i32 %t10, 1
  br i1 %t7, label %b2, label %b4
b1:
  br label %b1
b2:
  %t12 = load i64, ptr %i
  %t13 = trunc i64 %t12 to i8
  %t14 = add i8 %t13, 1
  %t15 = zext i8 %t14 to i64
  store i64 %t15, ptr %i
  %t16 = zext i8 %t14 to i32
  %t17 = load i8, ptr %m0
  %t18 = zext i8 %t17 to i32
  %t11 = icmp slt i32 %t16, %t18
  br i1 %t11, label %b3, label %b5
b3:
  %t24 = load i64, ptr %i
  %t25 = trunc i64 %t24 to i16
  %t26 = sext i16 %t25 to i64
  %t27 = trunc i64 %t26 to i8
  %t28 = load i8, ptr %m0
  %t23 = icmp eq i8 %t27, %t28
  br i1 %t23, label %b5, label %b4
b4:
  %t20 = load i8, ptr %a.addr, align 1
  %t21 = sext i8 %t20 to i64
  %t22 = trunc i64 %t21 to i32
  %t19 = icmp uge i32 %t22, 1
  br i1 %t19, label %b5, label %b1
b5:
  ret void
}
define void @f123(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 255
  store i32 %t2, ptr %s1
  store i64 127, ptr %i
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i16
  store i16 2, ptr %m1
  br label %b0
b0:
  call void @use()
  %t4 = load i64, ptr %i
  %t5 = trunc i64 %t4 to i32
  %t6 = add i32 %t5, 2
  %t7 = sext i32 %t6 to i64
  store i64 %t7, ptr %i
  %t8 = trunc i64 %t7 to i8
  %t9 = load i32, ptr %m0
  %t10 = trunc i32 %t9 to i8
  %t3 = icmp ugt i8 %t8, %t10
  br i1 %t3, label %b1, label %b1
b1:
  br label %b3
b2:
  call void @use()
  %t12 = load i64, ptr %i
  %t13 = trunc i64 %t12 to i16
  %t14 = load i16, ptr %m1
  %t11 = icmp slt i16 %t13, %t14
  br i1 %t11, label %b3, label %b3
b3:
  call void @use()
  ret void
}
define internal void @g124(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i32 0, ptr %i
  %m0 = alloca i16
  store i16 255, ptr %m0
  %m1 = alloca i8
  store i8 2, ptr %m1
  br label %b0
b0:
  %t6 = load i32, ptr %i
  %t7 = add i32 %t6, 3
  store i32 %t7, ptr %i
  %t5 = icmp ne i32 0, %t7
  br i1 %t5, label %b1, label %b1
b1:
  call void @use()
  %t9 = load i32, ptr %i
  %t10 = zext i32 %t9 to i64
  %t11 = load i8, ptr %m1
  %t12 = zext i8 %t11 to i64
  %t8 = icmp ult i64 %t10, %t12
  br i1 %t8, label %b2, label %b2
b2:
  call void @use()
  ret void
}
define void @f124(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i32 0, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i64
  store i64 256, ptr %m0
  br label %b0
b0:
  %t5 = load i32, ptr %j
  %t6 = zext i32 %t5 to i64
  %t7 = add i64 %t6, 3
  %t8 = trunc i64 %t7 to i32
  store i32 %t8, ptr %j
  call void @g124(i32 3, i32 1)
  br label %b1
b1:
  %t9 = load i32, ptr %i
  %t10 = add i32 %t9, 256
  store i32 %t10, ptr %i
  %t12 = load i16, ptr %s1, align 1
  %t13 = sext i16 %t12 to i32
  %t11 = icmp slt i32 %t13, 3
  br i1 %t11, label %b1, label %b2
b2:
  ret void
}
define internal void @g125(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %b, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 255
  store i32 %t2, ptr %s1
  %s2 = alloca i32
  %t3 = add i32 %a, 256
  store i32 %t3, ptr %s2
  store i32 0, ptr %i
  store i16 0, ptr %j
  %m0 = alloca i32
  store i32 257, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  call void @use()
  %t5 = load i8, ptr %s2, align 1
  %t6 = zext i8 %t5 to i32
  %t4 = icmp ne i32 %t6, 3
  br i1 %t4, label %b1, label %b1
b1:
  br label %b1
b2:
  call void @use()
  %t7 = load i16, ptr %j
  ret void
}
define void @f125(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i32
  %k = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 255
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 1
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i16 127, ptr %i
  store i32 127, ptr %j
  store i16 256, ptr %k
  %m0 = alloca i16
  store i16 255, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  call void @g125(i32 %a, i32 %a)
  %t7 = load i32, ptr %s1, align 1
  %t8 = trunc i32 %t7 to i16
  %t6 = icmp uge i16 %t8, 3
  br i1 %t6, label %b1, label %b2
b1:
  %t9 = load i16, ptr %i
  %t10 = trunc i16 %t9 to i8
  %t11 = add i8 %t10, 1
  %t12 = zext i8 %t11 to i16
  store i16 %t12, ptr %i
  br label %b6
b2:
  store i16 0, ptr %k
  %t13 = load i16, ptr %k
  %t14 = trunc i16 %t13 to i8
  %t15 = add i8 %t14, 1
  %t16 = zext i8 %t15 to i16
  store i16 %t16, ptr %k
  %t18 = load i32, ptr %s1, align 1
  %t17 = icmp uge i32 %t18, 3
  br i1 %t17, label %b5, label %b5
b3:
  store i32 0, ptr %j
  call void @use()
  %t32 = load i8, ptr %s1, align 1
  %t33 = sext i8 %t32 to i16
  %t34 = zext i16 %t33 to i64
  %t35 = trunc i64 %t34 to i8
  %t31 = icmp uge i8 %t35, 3
  br i1 %t31, label %b5, label %b5
b4:
  %t36 = load i16, ptr %i
  br label %b5
b5:
  store i16 2, ptr %i
  %t27 = load i16, ptr %k
  %t28 = zext i16 %t27 to i64
  %t29 = trunc i64 %t28 to i8
  %t30 = zext i8 %t29 to i16
  %t26 = icmp eq i16 %t30, 255
  br i1 %t26, label %b6, label %b7
b6:
  call void @use()
  %t20 = load i32, ptr %s1, align 1
  %t21 = trunc i32 %t20 to i16
  %t19 = icmp uge i16 %t21, 3
  br i1 %t19, label %b7, label %b7
b7:
  %t22 = load i32, ptr %j
  %t23 = zext i32 %t22 to i64
  %t24 = add i64 %t23, 256
  %t25 = trunc i64 %t24 to i32
  store i32 %t25, ptr %j
  ret void
}
define internal void @g126(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i8 0, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  %t3 = load i8, ptr %i
  call void @use()
  %t4 = load i8, ptr %i
  %t5 = add i8 %t4, 1
  store i8 %t5, ptr %i
  %t7 = load i8, ptr %i
  %t8 = zext i8 %t7 to i16
  %t9 = trunc i16 %t8 to i8
  %t10 = zext i8 %t9 to i16
  %t11 = load i8, ptr %m0
  %t12 = zext i8 %t11 to i16
  %t6 = icmp uge i16 %t10, %t12
  br i1 %t6, label %b4, label %b1
b1:
  %t14 = load i8, ptr %i
  %t15 = zext i8 %t14 to i64
  %t16 = trunc i64 %t15 to i32
  %t17 = trunc i32 %t16 to i16
  %t18 = load i8, ptr %m0
  %t19 = zext i8 %t18 to i16
  %t13 = icmp ugt i16 %t17, %t19
  br i1 %t13, label %b2, label %b1
b2:
  br label %b2
b3:
  store i8 1, ptr %i
  br label %b1
b4:
  ret void
}
define void @f126(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 1
  store i32 %t2, ptr %s1
  store i8 0, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  %t3 = load i8, ptr %i
  %t4 = add i8 %t3, 1
  store i8 %t4, ptr %i
  call void @use()
  %t6 = load i32, ptr %s0, align 1
  %t7 = sext i32 %t6 to i64
  %t8 = trunc i64 %t7 to i32
  %t5 = icmp sle i32 %t8, 255
  br i1 %t5, label %b2, label %b4
b1:
  call void @use()
  %t12 = load i8, ptr %i
  %t13 = sext i8 %t12 to i64
  %t14 = trunc i64 %t13 to i32
  %t11 = icmp sge i32 1, %t14
  br i1 %t11, label %b3, label %b4
b2:
  store i8 1, ptr %i
  br label %b1
b3:
  store i8 1, ptr %i
  %t16 = load i8, ptr %i
  %t15 = icmp ult i8 %t16, 3
  br i1 %t15, label %b5, label %b4
b4:
  %t10 = call i32 @input()
  %t9 = icmp slt i32 %t10, 3
  br i1 %t9, label %b7, label %b7
b5:
  call void @g126(i32 %b, i32 2)
  br label %b7
b6:
  br label %b7
b7:
  call void @use()
  ret void
}
define internal void @g127(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 256
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  store i32 0, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i8
  store i8 -1, ptr %m0
  %m1 = alloca i16
  store i16 2, ptr %m1
  br label %b0
b0:
  %t4 = load i8, ptr %j
  %t5 = sext i8 %t4 to i64
  %t6 = add i64 %t5, 1
  %t7 = trunc i64 %t6 to i8
  store i8 %t7, ptr %j
  %t9 = load i32, ptr %i
  %t10 = add i32 %t9, 1
  store i32 %t10, ptr %i
  %t11 = trunc i32 %t10 to i8
  %t12 = load i8, ptr %m0
  %t8 = icmp sle i8 %t12, %t11
  br i1 %t8, label %b3, label %b6
b1:
  call void @use()
  %t18 = load i32, ptr %i
  %t19 = add i32 %t18, 2
  store i32 %t19, ptr %i
  %t21 = load i8, ptr %j
  %t22 = load i8, ptr %m0
  %t20 = icmp sle i8 %t22, %t21
  br i1 %t20, label %b4, label %b4
b2:
  call void @use()
  %t24 = load i32, ptr %i
  %t25 = zext i32 %t24 to i64
  %t23 = icmp ule i64 %t25, 3
  br i1 %t23, label %b4, label %b7
b3:
  call void @use()
  store i32 0, ptr %i
  %t14 = trunc i32 %b to i16
  %t13 = icmp ult i16 %t14, 256
  br i1 %t13, label %b7, label %b1
b4:
  call void @use()
  %t15 = load i32, ptr %i
  %t17 = load i8, ptr %s1, align 1
  %t16 = icmp uge i8 %t17, 1
  br i1 %t16, label %b7, label %b6
b5:
  %t27 = load i8, ptr %s1, align 1
  %t28 = sext i8 %t27 to i16
  %t29 = trunc i16 %t28 to i8
  %t30 = zext i8 %t29 to i64
  %t26 = icmp uge i64 %t30, 1
  br i1 %t26, label %b6, label %b6
b6:
  br label %b4
b7:
  ret void
}
define void @f127(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i64
  %k = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %a, 127
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i64 254, ptr %i
  store i64 -1, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i16
  store i16 255, ptr %m0
  br label %b0
b0:
  %t7 = load i64, ptr %j
  %t8 = trunc i64 %t7 to i32
  %t9 = add i32 %t8, 1
  %t10 = zext i32 %t9 to i64
  store i64 %t10, ptr %j
  %t11 = load i32, ptr %k
  %t12 = add i32 %t11, 1
  store i32 %t12, ptr %k
  %t14 = load i32, ptr %a.addr, align 1
  %t15 = trunc i32 %t14 to i16
  %t16 = trunc i16 %t15 to i8
  %t17 = zext i8 %t16 to i64
  %t13 = icmp eq i64 %t17, 0
  br i1 %t13, label %b1, label %b2
b1:
  %t19 = load i32, ptr %a.addr, align 1
  %t20 = trunc i32 %t19 to i16
  %t21 = trunc i16 %t20 to i8
  %t22 = zext i8 %t21 to i64
  %t18 = icmp eq i64 %t22, 0
  br i1 %t18, label %b4, label %b2
b2:
  br label %b2
b3:
  call void @use()
  %t28 = load i64, ptr %i
  %t29 = trunc i64 %t28 to i8
  %t30 = zext i8 %t29 to i64
  %t27 = icmp ugt i64 254, %t30
  br i1 %t27, label %b4, label %b4
b4:
  %t23 = load i64, ptr %i
  %t24 = trunc i64 %t23 to i32
  %t25 = add i32 %t24, 1
  %t26 = zext i32 %t25 to i64
  store i64 %t26, ptr %i
  call void @use()
  ret void
}
define internal void @g128(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 127
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 256
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i32 2, ptr %i
  store i32 256, ptr %j
  store i32 127, ptr %k
  %m0 = alloca i64
  store i64 3, ptr %m0
  %m1 = alloca i32
  store i32 257, ptr %m1
  br label %b0
b0:
  br label %b2
b1:
  %t11 = load i32, ptr %i
  %t13 = load i32, ptr %i
  %t14 = trunc i32 %t13 to i8
  %t12 = icmp sle i8 -2, %t14
  br i1 %t12, label %b5, label %b3
b2:
  call void @use()
  %t7 = load i32, ptr %k
  %t8 = add i32 %t7, 1
  store i32 %t8, ptr %k
  %t9 = trunc i32 %t8 to i16
  %t10 = sext i16 %t9 to i64
  %t6 = icmp sle i64 %t10, 3
  br i1 %t6, label %b5, label %b5
b3:
  %t16 = load i8, ptr %s2, align 1
  %t17 = zext i8 %t16 to i32
  %t15 = icmp sge i32 %t17, 0
  br i1 %t15, label %b4, label %b5
b4:
  %t18 = load i32, ptr %i
  %t19 = load i32, ptr %i
  call void @use()
  br label %b3
b5:
  ret void
}
define void @f128(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  store i32 2, ptr %i
  store i64 1, ptr %j
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  call void @use()
  store i32 0, ptr %i
  %t2 = load i32, ptr %i
  %t3 = trunc i32 %t2 to i8
  %t4 = add i8 %t3, 1
  %t5 = sext i8 %t4 to i32
  store i32 %t5, ptr %i
  br label %b1
b1:
  call void @use()
  %t7 = load i64, ptr %j
  %t6 = icmp eq i64 1, %t7
  br i1 %t6, label %b3, label %b1
b2:
  %t13 = load i64, ptr %j
  %t14 = trunc i64 %t13 to i32
  %t15 = add i32 %t14, 2
  %t16 = sext i32 %t15 to i64
  store i64 %t16, ptr %j
  br label %b6
b3:
  %t8 = load i64, ptr %j
  %t10 = load i32, ptr %i
  %t11 = trunc i32 %t10 to i16
  %t9 = icmp ne i16 %t11, 3
  br i1 %t9, label %b4, label %b4
b4:
  call void @use()
  %t12 = load i32, ptr %i
  ret void
b5:
  br label %b4
b6:
  call void @g128(i32 2, i32 0)
  %t18 = call i32 @input()
  %t17 = icmp slt i32 %t18, 1
  br i1 %t17, label %b6, label %b7
b7:
  call void @use()
  ret void
}
define void @f129(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i16 0, ptr %i
  store i32 254, ptr %j
  %m0 = alloca i64
  store i64 1, ptr %m0
  br label %b0
b0:
  %t3 = load i16, ptr %i
  %t4 = trunc i16 %t3 to i8
  %t5 = add i8 %t4, 1
  %t6 = sext i8 %t5 to i16
  store i16 %t6, ptr %i
  call void @use()
  call void @use()
  br label %b2
b1:
  %t18 = trunc i32 %b to i8
  %t19 = zext i8 %t18 to i32
  %t20 = trunc i32 %t19 to i8
  %t17 = icmp eq i8 %t20, 0
  br i1 %t17, label %b2, label %b3
b2:
  %t7 = load i16, ptr %i
  %t8 = trunc i16 %t7 to i8
  %t9 = add i8 %t8, 1
  %t10 = zext i8 %t9 to i16
  store i16 %t10, ptr %i
  %t12 = load i16, ptr %i
  %t13 = trunc i16 %t12 to i8
  %t14 = zext i8 %t13 to i16
  %t15 = load i64, ptr %m0
  %t16 = trunc i64 %t15 to i16
  %t11 = icmp uge i16 %t14, %t16
  br i1 %t11, label %b3, label %b1
b3:
  ret void
}
define void @f130(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 256
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i16 254, ptr %i
  store i16 1, ptr %j
  %m0 = alloca i32
  store i32 256, ptr %m0
  br label %b0
b0:
  call void @use()
  call void @use()
  br label %b1
b1:
  store i16 2, ptr %i
  br label %b1
b2:
  call void @use()
  store i16 1, ptr %j
  %t5 = load i16, ptr %j
  %t6 = add i16 %t5, 3
  store i16 %t6, ptr %j
  %t8 = load i16, ptr %j
  %t9 = zext i16 %t8 to i64
  %t7 = icmp sgt i64 %t9, 0
  br i1 %t7, label %b1, label %b3
b3:
  %t10 = load i16, ptr %j
  br label %b1
b4:
  call void @use()
  call void @use()
  call void @use()
  ret void
}
define void @f131(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i8
  %k = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i16 1, ptr %i
  store i8 0, ptr %j
  store i8 -1, ptr %k
  %m0 = alloca i32
  store i32 257, ptr %m0
  br label %b0
b0:
  %t3 = load i8, ptr %k
  %t4 = sext i8 %t3 to i32
  %t5 = add i32 %t4, 1
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %k
  br label %b1
b1:
  call void @use()
  br label %b5
b2:
  %t7 = load i8, ptr %j
  %t8 = add i8 %t7, 1
  store i8 %t8, ptr %j
  call void @use()
  %t10 = call i32 @input()
  %t9 = icmp slt i32 %t10, 3
  br i1 %t9, label %b4, label %b4
b3:
  call void @use()
  call void @use()
  %t11 = load i16, ptr %i
  %t12 = trunc i16 %t11 to i8
  %t13 = add i8 %t12, 3
  %t14 = zext i8 %t13 to i16
  store i16 %t14, ptr %i
  %t16 = load i8, ptr %j
  %t17 = zext i8 %t16 to i32
  %t15 = icmp uge i32 %t17, 0
  br i1 %t15, label %b4, label %b4
b4:
  call void @use()
  call void @use()
  call void @use()
  %t19 = load i8, ptr %j
  %t18 = icmp sge i8 %t19, 2
  br i1 %t18, label %b5, label %b5
b5:
  store i16 2, ptr %i
  ret void
}
define internal void @g132(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 127
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i32 2, ptr %i
  %m0 = alloca i64
  store i64 3, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  %t6 = load i32, ptr %i
  %t7 = sext i32 %t6 to i64
  %t8 = add i64 %t7, 2
  %t9 = trunc i64 %t8 to i32
  store i32 %t9, ptr %i
  call void @use()
  %t11 = load i32, ptr %i
  %t12 = zext i32 %t11 to i64
  %t13 = load i64, ptr %m0
  %t10 = icmp sge i64 %t13, %t12
  br i1 %t10, label %b1, label %b1
b1:
  call void @use()
  %t14 = icmp eq i32 %a, 255
  br i1 %t14, label %b1, label %b2
b2:
  %t15 = load i32, ptr %i
  %t16 = add i32 %t15, 2
  store i32 %t16, ptr %i
  ret void
}
define void @f132(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  store i32 127, ptr %i
  store i32 -1, ptr %j
  %m0 = alloca i16
  store i16 1, ptr %m0
  br label %b0
b0:
  call void @use()
  call void @g132(i32 3, i32 1)
  br label %b2
b1:
  %t13 = load i32, ptr %i
  %t14 = load i16, ptr %m0
  %t15 = sext i16 %t14 to i32
  %t12 = icmp ne i32 %t13, %t15
  br i1 %t12, label %b2, label %b4
b2:
  %t2 = load i32, ptr %i
  %t3 = add i32 %t2, 256
  store i32 %t3, ptr %i
  call void @use()
  %t5 = sext i32 %b to i64
  %t4 = icmp sgt i64 %t5, 1
  br i1 %t4, label %b5, label %b5
b3:
  call void @use()
  %t17 = sext i32 %b to i64
  %t16 = icmp sgt i64 %t17, 1
  br i1 %t16, label %b5, label %b4
b4:
  %t19 = load i32, ptr %i
  %t20 = trunc i32 %t19 to i8
  %t18 = icmp ult i8 %t20, -1
  br i1 %t18, label %b2, label %b4
b5:
  call void @use()
  %t6 = load i32, ptr %j
  %t7 = add i32 %t6, 1
  store i32 %t7, ptr %j
  %t8 = load i32, ptr %j
  %t9 = sext i32 %t8 to i64
  %t10 = add i64 %t9, 1
  %t11 = trunc i64 %t10 to i32
  store i32 %t11, ptr %j
  ret void
}
define void @f133(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i16 0, ptr %i
  %m0 = alloca i16
  store i16 257, ptr %m0
  %m1 = alloca i8
  store i8 3, ptr %m1
  br label %b0
b0:
  %t3 = load i16, ptr %i
  %t4 = sext i16 %t3 to i64
  %t5 = add i64 %t4, 256
  %t6 = trunc i64 %t5 to i16
  store i16 %t6, ptr %i
  call void @use()
  %t8 = trunc i32 %b to i16
  %t7 = icmp slt i16 %t8, 256
  br i1 %t7, label %b3, label %b1
b1:
  store i16 0, ptr %i
  %t9 = load i16, ptr %i
  br label %b6
b2:
  store i16 2, ptr %i
  %t12 = load i16, ptr %i
  %t14 = load i32, ptr %a.addr, align 1
  %t15 = trunc i32 %t14 to i16
  %t16 = trunc i16 %t15 to i8
  %t13 = icmp sgt i8 %t16, -1
  br i1 %t13, label %b4, label %b3
b3:
  %t11 = trunc i32 %b to i8
  %t10 = icmp sle i8 %t11, 127
  br i1 %t10, label %b6, label %b6
b4:
  %t18 = load i32, ptr %a.addr, align 1
  %t19 = trunc i32 %t18 to i16
  %t20 = trunc i16 %t19 to i8
  %t17 = icmp sgt i8 %t20, -1
  br i1 %t17, label %b5, label %b5
b5:
  store i16 1, ptr %i
  %t21 = load i16, ptr %i
  %t23 = load i16, ptr %i
  %t24 = sext i16 %t23 to i64
  %t25 = load i16, ptr %m0
  %t26 = sext i16 %t25 to i64
  %t22 = icmp ult i64 %t24, %t26
  br i1 %t22, label %b6, label %b3
b6:
  ret void
}
define void @f134(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %b, 0
  store i32 %t1, ptr %s0
  store i16 0, ptr %i
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  call void @use()
  store i16 0, ptr %i
  br label %b2
b1:
  %t5 = trunc i32 %b to i8
  %t6 = zext i8 %t5 to i16
  %t4 = icmp sge i16 %t6, 1
  br i1 %t4, label %b2, label %b2
b2:
  call void @use()
  %t2 = load i16, ptr %i
  %t3 = add i16 %t2, 2
  store i16 %t3, ptr %i
  ret void
}
define internal void @g135(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 127
  store i32 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %b, 0
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i8 127, ptr %i
  store i32 1, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i16
  store i16 2, ptr %m1
  br label %b0
b0:
  %t6 = load i32, ptr %j
  call void @use()
  %t7 = load i8, ptr %i
  br label %b1
b1:
  %t9 = call i32 @input()
  %t8 = icmp slt i32 %t9, 2
  br i1 %t8, label %b3, label %b5
b2:
  %t13 = load i8, ptr %i
  %t14 = zext i8 %t13 to i32
  %t15 = zext i32 %t14 to i64
  %t16 = trunc i64 %t15 to i32
  %t17 = load i16, ptr %m1
  %t18 = zext i16 %t17 to i32
  %t12 = icmp slt i32 %t16, %t18
  br i1 %t12, label %b3, label %b3
b3:
  call void @use()
  br label %b5
b4:
  %t19 = load i32, ptr %j
  %t20 = trunc i32 %t19 to i8
  %t21 = add i8 %t20, 1
  %t22 = sext i8 %t21 to i32
  store i32 %t22, ptr %j
  call void @use()
  %t24 = sext i32 %a to i64
  %t23 = icmp sle i64 %t24, 2
  br i1 %t23, label %b5, label %b6
b5:
  %t10 = load i8, ptr %i
  %t11 = add i8 %t10, 0
  store i8 %t11, ptr %i
  br label %b1
b6:
  ret void
}
define void @f135(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 127
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 127
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i8 0, ptr %i
  store i32 256, ptr %j
  %m0 = alloca i16
  store i16 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t7 = load i8, ptr %i
  %t6 = icmp sle i8 %t7, -2
  br i1 %t6, label %b4, label %b4
b1:
  %t11 = load i8, ptr %i
  %t12 = load i8, ptr %i
  %t14 = sext i32 %b to i64
  %t15 = trunc i64 %t14 to i16
  %t13 = icmp ugt i16 %t15, 127
  br i1 %t13, label %b2, label %b2
b2:
  %t16 = load i8, ptr %i
  %t17 = add i8 %t16, 1
  store i8 %t17, ptr %i
  %t18 = load i32, ptr %j
  br label %b5
b3:
  %t20 = load i8, ptr %i
  %t21 = load i16, ptr %m0
  %t22 = trunc i16 %t21 to i8
  %t19 = icmp sle i8 %t20, %t22
  br i1 %t19, label %b4, label %b5
b4:
  call void @g135(i32 2, i32 1)
  call void @g135(i32 2, i32 0)
  %t9 = call i32 @input()
  %t8 = icmp slt i32 %t9, 2
  br i1 %t8, label %b4, label %b5
b5:
  %t10 = load i8, ptr %i
  ret void
}
define internal void @g136(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 127
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i32 1, ptr %i
  store i32 127, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  call void @use()
  store i32 0, ptr %j
  %t5 = load i32, ptr %i
  %t6 = zext i32 %t5 to i64
  %t7 = add i64 %t6, 3
  %t8 = trunc i64 %t7 to i32
  store i32 %t8, ptr %i
  br label %b1
b1:
  %t9 = load i32, ptr %j
  %t10 = load i32, ptr %j
  %t11 = add i32 %t10, 1
  store i32 %t11, ptr %j
  %t13 = load i32, ptr %j
  %t14 = load i64, ptr %m0
  %t15 = trunc i64 %t14 to i32
  %t12 = icmp sle i32 %t13, %t15
  br i1 %t12, label %b4, label %b3
b2:
  %t16 = load i32, ptr %i
  call void @use()
  %t18 = load i32, ptr %i
  %t19 = trunc i32 %t18 to i16
  %t20 = load i64, ptr %m0
  %t21 = trunc i64 %t20 to i16
  %t17 = icmp ule i16 %t19, %t21
  br i1 %t17, label %b4, label %b3
b3:
  ret void
b4:
  ret void
}
define void @f136(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 127
  store i32 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 256
  store i32 %t4, ptr %s2
  store i16 2, ptr %i
  %m0 = alloca i8
  store i8 3, ptr %m0
  br label %b0
b0:
  %t6 = load i8, ptr %s1, align 1
  %t5 = icmp ugt i8 %t6, -1
  br i1 %t5, label %b3, label %b1
b1:
  %t7 = load i16, ptr %i
  %t8 = add i16 %t7, 255
  store i16 %t8, ptr %i
  ret void
b2:
  call void @use()
  call void @use()
  %t10 = load i16, ptr %i
  %t12 = load i16, ptr %i
  %t13 = zext i16 %t12 to i64
  %t11 = icmp ne i64 %t13, 4
  br i1 %t11, label %b3, label %b1
b3:
  %t9 = load i16, ptr %i
  ret void
}
define internal void @g137(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 256
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i8 0, ptr %i
  %m0 = alloca i32
  store i32 256, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  %t5 = load i8, ptr %i
  %t6 = sext i8 %t5 to i32
  %t7 = add i32 %t6, 1
  %t8 = trunc i32 %t7 to i8
  store i8 %t8, ptr %i
  %t9 = icmp ne i32 %a, 127
  br i1 %t9, label %b2, label %b2
b1:
  call void @use()
  call void @use()
  br label %b1
b2:
  call void @use()
  br label %b4
b3:
  call void @use()
  call void @use()
  br label %b2
b4:
  store i8 0, ptr %i
  store i8 0, ptr %i
  ret void
}
define void @f137(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 256
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 256
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i32 2, ptr %i
  store i8 2, ptr %j
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t6 = load i8, ptr %j
  %t7 = sext i8 %t6 to i64
  %t8 = add i64 %t7, 1
  %t9 = trunc i64 %t8 to i8
  store i8 %t9, ptr %j
  %t10 = load i32, ptr %i
  %t11 = trunc i32 %t10 to i8
  %t12 = add i8 %t11, 1
  %t13 = zext i8 %t12 to i32
  store i32 %t13, ptr %i
  br label %b1
b1:
  store i32 2, ptr %i
  call void @use()
  %t14 = icmp sgt i32 %b, 1
  br i1 %t14, label %b4, label %b4
b2:
  call void @g137(i32 256, i32 %b)
  call void @g137(i32 %b, i32 0)
  %t18 = load i8, ptr %j
  %t19 = zext i8 %t18 to i16
  %t20 = zext i16 %t19 to i32
  %t21 = load i8, ptr %m0
  %t22 = zext i8 %t21 to i32
  %t17 = icmp eq i32 %t20, %t22
  br i1 %t17, label %b3, label %b3
b3:
  call void @g137(i32 1, i32 0)
  call void @use()
  %t24 = trunc i32 %b to i8
  %t25 = sext i8 %t24 to i64
  %t26 = trunc i64 %t25 to i32
  %t23 = icmp sgt i32 %t26, 1
  br i1 %t23, label %b4, label %b4
b4:
  %t15 = load i32, ptr %i
  %t16 = load i32, ptr %i
  ret void
}
define void @f138(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 1, ptr %i
  store i32 254, ptr %j
  store i32 255, ptr %k
  %m0 = alloca i64
  store i64 255, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b4
b1:
  %t5 = load i32, ptr %j
  %t6 = sext i32 %t5 to i64
  %t7 = add i64 %t6, 2
  %t8 = trunc i64 %t7 to i32
  store i32 %t8, ptr %j
  br label %b4
b2:
  %t3 = load i32, ptr %k
  %t4 = add i32 %t3, 1
  store i32 %t4, ptr %k
  call void @use()
  br label %b4
b3:
  %t10 = load i32, ptr %k
  %t11 = trunc i32 %t10 to i16
  %t12 = load i32, ptr %m1
  %t13 = trunc i32 %t12 to i16
  %t9 = icmp ugt i16 %t11, %t13
  br i1 %t9, label %b3, label %b4
b4:
  br label %b2
b5:
  ret void
}
define void @f139(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 255
  store i32 %t2, ptr %s1
  %s2 = alloca i8
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s2
  store i32 -1, ptr %i
  store i16 0, ptr %j
  store i8 1, ptr %k
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  call void @use()
  store i32 2, ptr %i
  %t6 = load i32, ptr %i
  %t7 = trunc i32 %t6 to i16
  %t5 = icmp eq i16 %t7, 2
  br i1 %t5, label %b2, label %b2
b1:
  call void @use()
  %t16 = zext i32 %a to i64
  %t17 = trunc i64 %t16 to i8
  %t18 = zext i8 %t17 to i64
  %t15 = icmp uge i64 %t18, 128
  br i1 %t15, label %b3, label %b3
b2:
  call void @use()
  %t9 = load i8, ptr %k
  %t8 = icmp ult i8 %t9, -2
  br i1 %t8, label %b4, label %b3
b3:
  %t11 = load i32, ptr %i
  %t12 = trunc i32 %t11 to i8
  %t13 = add i8 %t12, 1
  %t14 = sext i8 %t13 to i32
  store i32 %t14, ptr %i
  %t10 = icmp ule i8 -1, %t13
  br i1 %t10, label %b4, label %b4
b4:
  ret void
}
define internal void @g140(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i8
  %k = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 1
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i16 2, ptr %i
  store i8 -1, ptr %j
  store i64 0, ptr %k
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  call void @use()
  br label %b1
b1:
  br label %b3
b2:
  call void @use()
  br label %b1
b3:
  %t6 = load i64, ptr %k
  store i8 2, ptr %j
  ret void
}
define void @f140(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 1
  store i32 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 256
  store i32 %t4, ptr %s2
  store i64 256, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  %t5 = load i32, ptr %j
  %t6 = trunc i32 %t5 to i8
  %t7 = add i8 %t6, 2
  %t8 = sext i8 %t7 to i32
  store i32 %t8, ptr %j
  %t9 = load i64, ptr %i
  %t10 = add i64 %t9, 1
  store i64 %t10, ptr %i
  %t12 = load i64, ptr %i
  %t13 = load i64, ptr %m0
  %t11 = icmp ult i64 %t13, %t12
  br i1 %t11, label %b2, label %b2
b1:
  call void @g140(i32 2, i32 %b)
  call void @use()
  %t16 = trunc i32 %a to i8
  %t15 = icmp ule i8 %t16, 2
  br i1 %t15, label %b2, label %b2
b2:
  %t14 = load i64, ptr %i
  ret void
}
define internal void @g141(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 256, ptr %i
  store i16 127, ptr %j
  %m0 = alloca i32
  store i32 255, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  store i16 2, ptr %j
  %t4 = trunc i32 %a to i16
  %t5 = zext i16 %t4 to i64
  %t3 = icmp sge i64 %t5, 127
  br i1 %t3, label %b1, label %b1
b1:
  %t6 = load i32, ptr %i
  call void @use()
  call void @use()
  %t7 = icmp sge i32 %a, 128
  br i1 %t7, label %b2, label %b3
b2:
  %t9 = load i16, ptr %j
  %t10 = add i16 %t9, 2
  store i16 %t10, ptr %j
  %t11 = trunc i16 %t10 to i8
  %t12 = zext i8 %t11 to i16
  %t13 = load i32, ptr %m1
  %t14 = trunc i32 %t13 to i16
  %t8 = icmp ugt i16 %t14, %t12
  br i1 %t8, label %b3, label %b3
b3:
  ret void
}
define void @f141(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %a, 256
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i8 0, ptr %i
  store i8 2, ptr %j
  %m0 = alloca i32
  store i32 255, ptr %m0
  br label %b0
b0:
  %t7 = load i8, ptr %j
  %t8 = sext i8 %t7 to i32
  %t9 = add i32 %t8, 255
  %t10 = trunc i32 %t9 to i8
  store i8 %t10, ptr %j
  call void @use()
  br label %b3
b1:
  %t20 = load i8, ptr %j
  %t21 = zext i8 %t20 to i16
  %t22 = zext i16 %t21 to i32
  %t23 = zext i32 %t22 to i64
  %t19 = icmp ult i64 %t23, 1
  br i1 %t19, label %b2, label %b4
b2:
  call void @use()
  store i8 0, ptr %j
  br label %b3
b3:
  %t11 = load i8, ptr %i
  %t12 = sext i8 %t11 to i32
  %t13 = add i32 %t12, 255
  %t14 = trunc i32 %t13 to i8
  store i8 %t14, ptr %i
  br label %b4
b4:
  call void @use()
  %t15 = icmp sge i32 %b, 1
  br i1 %t15, label %b7, label %b5
b5:
  call void @use()
  call void @use()
  %t16 = icmp uge i32 %a, 256
  br i1 %t16, label %b1, label %b6
b6:
  %t25 = call i32 @input()
  %t24 = icmp slt i32 %t25, 3
  br i1 %t24, label %b7, label %b7
b7:
  %t17 = load i8, ptr %i
  %t18 = add i8 %t17, 0
  store i8 %t18, ptr %i
  ret void
}
define void @f142(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 1
  store i32 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 256
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i32 0, ptr %i
  %m0 = alloca i32
  store i32 1, ptr %m0
  br label %b0
b0:
  %t7 = load i32, ptr %s1, align 1
  %t8 = sext i32 %t7 to i64
  %t6 = icmp sgt i64 %t8, 255
  br i1 %t6, label %b1, label %b6
b1:
  ret void
b2:
  br label %b6
b3:
  call void @use()
  %t14 = load i32, ptr %i
  %t13 = icmp slt i32 %t14, -1
  br i1 %t13, label %b4, label %b2
b4:
  %t16 = load i32, ptr %i
  %t15 = icmp ne i32 1, %t16
  br i1 %t15, label %b6, label %b5
b5:
  %t18 = load i32, ptr %i
  %t17 = icmp sle i32 4, %t18
  br i1 %t17, label %b6, label %b6
b6:
  %t9 = load i32, ptr %i
  %t10 = trunc i32 %t9 to i8
  %t11 = add i8 %t10, 0
  %t12 = zext i8 %t11 to i32
  store i32 %t12, ptr %i
  ret void
}
define void @f143(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i32 0, ptr %i
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  %t4 = load i32, ptr %i
  %t5 = add i32 %t4, 3
  store i32 %t5, ptr %i
  %t7 = trunc i32 %a to i8
  %t8 = zext i8 %t7 to i16
  %t9 = zext i16 %t8 to i32
  %t6 = icmp ne i32 %t9, 255
  br i1 %t6, label %b5, label %b5
b1:
  store i32 0, ptr %i
  %t13 = load i32, ptr %i
  %t14 = trunc i32 %t13 to i8
  %t15 = zext i8 %t14 to i64
  %t16 = load i64, ptr %m0
  %t12 = icmp ugt i64 %t15, %t16
  br i1 %t12, label %b5, label %b4
b2:
  call void @use()
  call void @use()
  %t20 = load i32, ptr %i
  %t21 = trunc i32 %t20 to i8
  %t19 = icmp ne i8 %t21, 0
  br i1 %t19, label %b3, label %b5
b3:
  call void @use()
  %t22 = load i32, ptr %i
  %t24 = trunc i32 %a to i8
  %t25 = zext i8 %t24 to i16
  %t26 = zext i16 %t25 to i32
  %t23 = icmp ne i32 %t26, 255
  br i1 %t23, label %b4, label %b6
b4:
  %t17 = load i32, ptr %i
  call void @use()
  %t18 = icmp ne i32 %a, 255
  br i1 %t18, label %b5, label %b5
b5:
  call void @use()
  %t11 = load i32, ptr %i
  %t10 = icmp sgt i32 2, %t11
  br i1 %t10, label %b4, label %b1
b6:
  ret void
}
define internal void @g144(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %a, 0
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i8 2, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i64
  store i64 3, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b1
b1:
  call void @use()
  call void @use()
  %t8 = load i8, ptr %s0, align 1
  %t7 = icmp sge i8 %t8, 1
  br i1 %t7, label %b3, label %b2
b2:
  call void @use()
  %t10 = load i8, ptr %i
  %t11 = zext i8 %t10 to i64
  %t9 = icmp ugt i64 2, %t11
  br i1 %t9, label %b4, label %b2
b3:
  %t12 = load i8, ptr %i
  %t13 = sext i8 %t12 to i32
  %t14 = add i32 %t13, 1
  %t15 = trunc i32 %t14 to i8
  store i8 %t15, ptr %i
  call void @use()
  br label %b2
b4:
  ret void
}
define void @f144(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %k = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i8 -1, ptr %i
  store i16 -1, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i16
  store i16 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t6 = call i32 @input()
  %t5 = icmp slt i32 %t6, 1
  br i1 %t5, label %b4, label %b5
b1:
  %t24 = load i8, ptr %i
  %t26 = load i32, ptr %a.addr, align 1
  %t27 = sext i32 %t26 to i64
  %t25 = icmp uge i64 %t27, 2
  br i1 %t25, label %b3, label %b2
b2:
  store i16 0, ptr %j
  %t19 = load i8, ptr %i
  %t20 = add i8 %t19, 3
  store i8 %t20, ptr %i
  %t22 = load i8, ptr %k
  %t23 = zext i8 %t22 to i32
  %t21 = icmp slt i32 %t23, -1
  br i1 %t21, label %b2, label %b7
b3:
  %t29 = load i32, ptr %a.addr, align 1
  %t30 = trunc i32 %t29 to i8
  %t31 = zext i8 %t30 to i16
  %t28 = icmp uge i16 %t31, 2
  br i1 %t28, label %b7, label %b6
b4:
  call void @use()
  %t7 = load i16, ptr %j
  %t8 = add i16 %t7, 3
  store i16 %t8, ptr %j
  call void @use()
  br label %b6
b5:
  %t9 = load i8, ptr %k
  %t10 = sext i8 %t9 to i32
  %t11 = add i32 %t10, 256
  %t12 = trunc i32 %t11 to i8
  store i8 %t12, ptr %k
  %t14 = load i32, ptr %a.addr, align 1
  %t15 = sext i32 %t14 to i64
  %t13 = icmp uge i64 %t15, 2
  br i1 %t13, label %b2, label %b6
b6:
  call void @use()
  call void @g144(i32 3, i32 0)
  %t17 = load i16, ptr %j
  %t18 = sext i16 %t17 to i64
  %t16 = icmp uge i64 %t18, 4
  br i1 %t16, label %b7, label %b7
b7:
  call void @use()
  ret void
}
define internal void @g145(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %a, 1
  store i32 %t5, ptr %s2
  store i32 1, ptr %i
  store i16 0, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t6 = load i32, ptr %i
  %t7 = zext i32 %t6 to i64
  %t8 = add i64 %t7, 1
  %t9 = trunc i64 %t8 to i32
  store i32 %t9, ptr %i
  %t11 = load i16, ptr %j
  %t12 = sext i16 %t11 to i32
  %t13 = trunc i32 %t12 to i16
  %t14 = trunc i16 %t13 to i8
  %t15 = load i64, ptr %m0
  %t16 = trunc i64 %t15 to i8
  %t10 = icmp sle i8 %t14, %t16
  br i1 %t10, label %b2, label %b2
b1:
  call void @use()
  ret void
b2:
  %t17 = load i32, ptr %i
  %t18 = add i32 %t17, 255
  store i32 %t18, ptr %i
  %t19 = load i16, ptr %j
  %t20 = trunc i16 %t19 to i8
  %t21 = add i8 %t20, 0
  %t22 = sext i8 %t21 to i16
  store i16 %t22, ptr %j
  ret void
b3:
  store i32 0, ptr %i
  %t24 = load i16, ptr %j
  %t25 = trunc i16 %t24 to i8
  %t26 = load i64, ptr %m0
  %t27 = trunc i64 %t26 to i8
  %t23 = icmp ne i8 %t25, %t27
  br i1 %t23, label %b6, label %b7
b4:
  store i16 0, ptr %j
  call void @use()
  %t29 = load i16, ptr %s1, align 1
  %t28 = icmp eq i16 %t29, 1
  br i1 %t28, label %b7, label %b6
b5:
  call void @use()
  br label %b4
b6:
  store i32 0, ptr %i
  %t30 = load i16, ptr %j
  br label %b7
b7:
  ret void
}
define void @f145(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %b, 127
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i32 256, ptr %i
  %m0 = alloca i8
  store i8 -1, ptr %m0
  br label %b0
b0:
  %t8 = load i8, ptr %s0, align 1
  %t7 = icmp ugt i8 %t8, -1
  br i1 %t7, label %b1, label %b1
b1:
  %t9 = load i32, ptr %i
  %t10 = trunc i32 %t9 to i8
  %t11 = add i8 %t10, 1
  %t12 = sext i8 %t11 to i32
  store i32 %t12, ptr %i
  call void @use()
  br label %b1
b2:
  store i32 0, ptr %i
  ret void
}
define void @f146(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %a, 256
  store i32 %t2, ptr %s1
  store i32 255, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i16
  store i16 255, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b2
b1:
  call void @use()
  br label %b2
b2:
  %t3 = load i32, ptr %j
  call void @use()
  br label %b3
b3:
  ret void
}
define void @f147(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i32 255, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  br label %b5
b1:
  %t26 = load i8, ptr %j
  %t27 = add i8 %t26, -1
  store i8 %t27, ptr %j
  br label %b4
b2:
  br label %b2
b3:
  %t16 = zext i32 %a to i64
  %t15 = icmp ugt i64 %t16, 128
  br i1 %t15, label %b4, label %b6
b4:
  %t17 = load i8, ptr %j
  %t19 = load i8, ptr %s1, align 1
  %t20 = sext i8 %t19 to i32
  %t21 = sext i32 %t20 to i64
  %t18 = icmp eq i64 %t21, 128
  br i1 %t18, label %b6, label %b3
b5:
  %t5 = load i32, ptr %i
  %t6 = add i32 %t5, 3
  store i32 %t6, ptr %i
  %t7 = load i32, ptr %i
  %t8 = trunc i32 %t7 to i8
  %t9 = add i8 %t8, -1
  %t10 = sext i8 %t9 to i32
  store i32 %t10, ptr %i
  %t12 = load i8, ptr %s1, align 1
  %t13 = sext i8 %t12 to i32
  %t14 = sext i32 %t13 to i64
  %t11 = icmp eq i64 %t14, 128
  br i1 %t11, label %b6, label %b3
b6:
  call void @use()
  %t23 = load i8, ptr %s1, align 1
  %t24 = sext i8 %t23 to i32
  %t25 = sext i32 %t24 to i64
  %t22 = icmp eq i64 %t25, 128
  br i1 %t22, label %b2, label %b4
b7:
  ret void
}
define internal void @g148(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 256
  store i32 %t1, ptr %s0
  store i8 -1, ptr %i
  store i32 0, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i16
  store i16 255, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  br label %b2
b1:
  call void @use()
  call void @use()
  br label %b3
b2:
  call void @use()
  call void @use()
  call void @use()
  ret void
b3:
  call void @use()
  call void @use()
  %t2 = load i8, ptr %i
  %t3 = add i8 %t2, 0
  store i8 %t3, ptr %i
  %t5 = load i8, ptr %i
  %t4 = icmp ugt i8 2, %t5
  br i1 %t4, label %b4, label %b4
b4:
  ret void
}
define void @f148(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 255
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i64 0, ptr %i
  store i32 127, ptr %j
  %m0 = alloca i64
  store i64 3, ptr %m0
  br label %b0
b0:
  %t4 = load i64, ptr %i
  %t5 = trunc i64 %t4 to i8
  %t6 = add i8 %t5, -1
  %t7 = zext i8 %t6 to i64
  store i64 %t7, ptr %i
  store i32 0, ptr %j
  %t9 = load i64, ptr %i
  %t10 = trunc i64 %t9 to i16
  %t11 = sext i16 %t10 to i64
  %t12 = load i64, ptr %m0
  %t8 = icmp ne i64 %t11, %t12
  br i1 %t8, label %b7, label %b2
b1:
  %t28 = trunc i32 %b to i16
  %t29 = trunc i16 %t28 to i8
  %t30 = zext i8 %t29 to i32
  %t27 = icmp ne i32 %t30, 0
  br i1 %t27, label %b4, label %b7
b2:
  %t13 = load i64, ptr %i
  %t14 = icmp ne i32 %b, 0
  br i1 %t14, label %b4, label %b5
b3:
  %t31 = load i64, ptr %i
  br label %b1
b4:
  %t15 = load i32, ptr %j
  %t16 = sext i32 %t15 to i64
  %t17 = add i64 %t16, 1
  %t18 = trunc i64 %t17 to i32
  store i32 %t18, ptr %j
  call void @use()
  %t19 = load i64, ptr %i
  %t21 = load i32, ptr %j
  %t22 = sext i32 %t21 to i64
  %t23 = trunc i64 %t22 to i32
  %t24 = trunc i32 %t23 to i8
  %t20 = icmp sle i8 %t24, 0
  br i1 %t20, label %b5, label %b6
b5:
  %t26 = call i32 @input()
  %t25 = icmp slt i32 %t26, 3
  br i1 %t25, label %b7, label %b7
b6:
  br label %b6
b7:
  call void @use()
  ret void
}
define void @f149(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 1
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i32 0, ptr %i
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i16
  store i16 257, ptr %m1
  br label %b0
b0:
  call void @use()
  %t8 = load i16, ptr %s1, align 1
  %t9 = sext i16 %t8 to i32
  %t10 = trunc i32 %t9 to i8
  %t7 = icmp ugt i8 %t10, 3
  br i1 %t7, label %b4, label %b4
b1:
  call void @use()
  call void @use()
  br label %b2
b2:
  call void @use()
  call void @use()
  br label %b3
b3:
  br label %b4
b4:
  call void @use()
  %t11 = load i32, ptr %i
  %t12 = add i32 %t11, 1
  store i32 %t12, ptr %i
  ret void
}
define internal void @g150(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i8 1, ptr %i
  store i8 0, ptr %j
  store i32 1, ptr %k
  %m0 = alloca i8
  store i8 3, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  store i32 2, ptr %k
  %t4 = call i32 @input()
  %t3 = icmp slt i32 %t4, 3
  br i1 %t3, label %b2, label %b3
b1:
  %t15 = load i32, ptr %k
  %t16 = trunc i32 %t15 to i8
  %t17 = load i32, ptr %m1
  %t18 = trunc i32 %t17 to i8
  %t14 = icmp ne i8 %t18, %t16
  br i1 %t14, label %b4, label %b2
b2:
  %t5 = load i32, ptr %k
  %t6 = add i32 %t5, 1
  store i32 %t6, ptr %k
  %t7 = icmp ult i32 %a, 256
  br i1 %t7, label %b4, label %b5
b3:
  %t8 = load i8, ptr %j
  %t9 = add i8 %t8, 0
  store i8 %t9, ptr %j
  br label %b5
b4:
  store i32 0, ptr %k
  call void @use()
  %t11 = load i32, ptr %k
  %t12 = load i8, ptr %m0
  %t13 = sext i8 %t12 to i32
  %t10 = icmp ugt i32 %t11, %t13
  br i1 %t10, label %b5, label %b5
b5:
  store i8 1, ptr %i
  ret void
}
define void @f150(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %a, 1
  store i32 %t2, ptr %s1
  store i16 256, ptr %i
  store i32 -1, ptr %j
  %m0 = alloca i16
  store i16 1, ptr %m0
  br label %b0
b0:
  call void @use()
  br label %b2
b1:
  call void @use()
  %t4 = load i16, ptr %i
  %t5 = load i16, ptr %m0
  %t3 = icmp sge i16 %t4, %t5
  br i1 %t3, label %b2, label %b2
b2:
  call void @use()
  ret void
}
define internal void @g151(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i16 255, ptr %i
  store i64 0, ptr %j
  %m0 = alloca i16
  store i16 2, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  %t3 = load i64, ptr %j
  %t4 = add i64 %t3, 256
  store i64 %t4, ptr %j
  %t5 = load i64, ptr %j
  %t6 = trunc i64 %t5 to i8
  %t7 = add i8 %t6, 1
  %t8 = zext i8 %t7 to i64
  store i64 %t8, ptr %j
  br label %b2
b1:
  call void @use()
  %t11 = load i64, ptr %j
  %t12 = trunc i64 %t11 to i16
  %t13 = zext i16 %t12 to i32
  %t14 = zext i32 %t13 to i64
  %t10 = icmp uge i64 %t14, 256
  br i1 %t10, label %b1, label %b2
b2:
  %t9 = load i16, ptr %i
  store i16 2, ptr %i
  call void @use()
  ret void
}
define void @f151(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %a, 127
  store i32 %t2, ptr %s1
  store i32 1, ptr %i
  %m0 = alloca i8
  store i8 2, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  %t3 = load i32, ptr %i
  %t4 = trunc i32 %t3 to i8
  %t5 = add i8 %t4, 1
  %t6 = zext i8 %t5 to i32
  store i32 %t6, ptr %i
  store i32 0, ptr %i
  %t8 = load i32, ptr %i
  %t9 = trunc i32 %t8 to i8
  %t10 = load i16, ptr %m1
  %t11 = trunc i16 %t10 to i8
  %t7 = icmp uge i8 %t9, %t11
  br i1 %t7, label %b1, label %b5
b1:
  ret void
b2:
  %t12 = load i32, ptr %i
  %t13 = trunc i32 %t12 to i8
  %t14 = add i8 %t13, 1
  %t15 = sext i8 %t14 to i32
  store i32 %t15, ptr %i
  %t16 = load i32, ptr %i
  %t17 = add i32 %t16, 255
  store i32 %t17, ptr %i
  br label %b1
b3:
  call void @use()
  %t18 = load i32, ptr %i
  %t19 = trunc i32 %t18 to i8
  %t20 = add i8 %t19, 1
  %t21 = sext i8 %t20 to i32
  store i32 %t21, ptr %i
  br label %b1
b4:
  br label %b2
b5:
  ret void
}
define internal void @g152(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i64 0, ptr %i
  store i16 0, ptr %j
  %m0 = alloca i8
  store i8 2, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  %t5 = load i64, ptr %i
  %t7 = zext i32 %b to i64
  %t6 = icmp eq i64 %t7, 0
  br i1 %t6, label %b6, label %b7
b1:
  %t21 = load i64, ptr %i
  call void @use()
  br label %b6
b2:
  %t15 = load i16, ptr %s0, align 1
  %t16 = trunc i16 %t15 to i8
  %t17 = zext i8 %t16 to i16
  %t18 = sext i16 %t17 to i64
  %t14 = icmp sgt i64 %t18, 0
  br i1 %t14, label %b6, label %b5
b3:
  call void @use()
  ret void
b4:
  %t13 = load i16, ptr %j
  %t12 = icmp sgt i16 %t13, 4
  br i1 %t12, label %b2, label %b6
b5:
  %t20 = zext i32 %b to i64
  %t19 = icmp eq i64 %t20, 0
  br i1 %t19, label %b6, label %b7
b6:
  %t8 = load i16, ptr %j
  %t9 = trunc i16 %t8 to i8
  %t10 = add i8 %t9, 1
  %t11 = sext i8 %t10 to i16
  store i16 %t11, ptr %j
  br label %b4
b7:
  ret void
}
define void @f152(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i16
  %k = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 256
  store i32 %t3, ptr %s1
  store i16 0, ptr %i
  store i16 0, ptr %j
  store i8 2, ptr %k
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t4 = load i8, ptr %k
  %t5 = add i8 %t4, 1
  store i8 %t5, ptr %k
  %t7 = load i16, ptr %j
  %t8 = add i16 %t7, 1
  store i16 %t8, ptr %j
  %t9 = sext i16 %t8 to i32
  %t10 = load i8, ptr %m0
  %t11 = zext i8 %t10 to i32
  %t6 = icmp slt i32 %t11, %t9
  br i1 %t6, label %b5, label %b1
b1:
  %t12 = load i16, ptr %j
  br label %b2
b2:
  call void @use()
  %t19 = load i16, ptr %j
  %t20 = sext i16 %t19 to i32
  %t21 = trunc i32 %t20 to i8
  %t18 = icmp sge i8 %t21, -1
  br i1 %t18, label %b5, label %b2
b3:
  %t23 = load i8, ptr %s0, align 1
  %t22 = icmp eq i8 %t23, 1
  br i1 %t22, label %b5, label %b4
b4:
  store i16 0, ptr %i
  %t25 = load i32, ptr %s1, align 1
  %t26 = zext i32 %t25 to i64
  %t24 = icmp slt i64 %t26, 256
  br i1 %t24, label %b5, label %b5
b5:
  %t13 = load i16, ptr %j
  %t14 = zext i16 %t13 to i64
  %t15 = add i64 %t14, 1
  %t16 = trunc i64 %t15 to i16
  store i16 %t16, ptr %j
  %t17 = load i16, ptr %i
  ret void
}
define void @f153(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 1
  store i32 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 256
  store i32 %t4, ptr %s2
  store i32 256, ptr %i
  %m0 = alloca i64
  store i64 3, ptr %m0
  %m1 = alloca i32
  store i32 256, ptr %m1
  br label %b0
b0:
  call void @use()
  %t5 = load i32, ptr %i
  %t7 = call i32 @input()
  %t6 = icmp slt i32 %t7, 1
  br i1 %t6, label %b3, label %b2
b1:
  %t16 = load i32, ptr %i
  %t15 = icmp slt i32 %t16, 3
  br i1 %t15, label %b3, label %b1
b2:
  call void @use()
  %t9 = load i32, ptr %i
  %t10 = load i32, ptr %m1
  %t8 = icmp ult i32 %t9, %t10
  br i1 %t8, label %b3, label %b3
b3:
  %t11 = load i32, ptr %i
  %t12 = trunc i32 %t11 to i8
  %t13 = add i8 %t12, 3
  %t14 = zext i8 %t13 to i32
  store i32 %t14, ptr %i
  ret void
}
define internal void @g154(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  store i64 1, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t2 = icmp eq i32 %a, 255
  br i1 %t2, label %b4, label %b4
b1:
  call void @use()
  %t8 = load i64, ptr %i
  %t7 = icmp ule i64 3, %t8
  br i1 %t7, label %b1, label %b7
b2:
  %t10 = load i32, ptr %a.addr, align 1
  %t11 = zext i32 %t10 to i64
  %t9 = icmp sge i64 %t11, 255
  br i1 %t9, label %b3, label %b4
b3:
  call void @use()
  call void @use()
  br label %b2
b4:
  store i32 1, ptr %j
  call void @use()
  br label %b6
b5:
  %t12 = load i64, ptr %i
  %t13 = add i64 %t12, 255
  store i64 %t13, ptr %i
  br label %b6
b6:
  call void @use()
  %t4 = call i32 @input()
  %t3 = icmp slt i32 %t4, 2
  br i1 %t3, label %b7, label %b7
b7:
  %t5 = load i32, ptr %j
  %t6 = add i32 %t5, 1
  store i32 %t6, ptr %j
  call void @use()
  call void @use()
  ret void
}
define void @f154(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i16 254, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i32
  store i32 257, ptr %m0
  %m1 = alloca i64
  store i64 255, ptr %m1
  br label %b0
b0:
  %t3 = load i16, ptr %i
  %t4 = zext i16 %t3 to i32
  %t5 = add i32 %t4, 1
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %i
  %t8 = load i32, ptr %j
  %t9 = load i32, ptr %m0
  %t7 = icmp ugt i32 %t8, %t9
  br i1 %t7, label %b3, label %b3
b1:
  %t26 = load i32, ptr %j
  %t27 = trunc i32 %t26 to i16
  %t28 = sext i16 %t27 to i32
  %t29 = zext i32 %t28 to i64
  %t30 = load i64, ptr %m1
  %t25 = icmp uge i64 %t29, %t30
  br i1 %t25, label %b5, label %b5
b2:
  call void @g154(i32 %b, i32 3)
  %t22 = load i32, ptr %j
  %t23 = load i32, ptr %m0
  %t21 = icmp sgt i32 %t22, %t23
  br i1 %t21, label %b4, label %b4
b3:
  %t10 = load i32, ptr %j
  %t11 = add i32 %t10, 1
  store i32 %t11, ptr %j
  %t13 = load i16, ptr %i
  %t14 = load i64, ptr %m1
  %t15 = trunc i64 %t14 to i16
  %t12 = icmp uge i16 %t13, %t15
  br i1 %t12, label %b4, label %b4
b4:
  %t16 = load i32, ptr %j
  %t18 = load i32, ptr %j
  %t19 = trunc i32 %t18 to i8
  %t20 = zext i8 %t19 to i32
  %t17 = icmp uge i32 1, %t20
  br i1 %t17, label %b5, label %b2
b5:
  %t24 = load i16, ptr %i
  ret void
}
define internal void @g155(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 127
  store i32 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 0
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i8 -1, ptr %i
  store i16 254, ptr %j
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  call void @use()
  call void @use()
  %t6 = load i8, ptr %i
  %t7 = sext i8 %t6 to i32
  %t8 = add i32 %t7, 256
  %t9 = trunc i32 %t8 to i8
  store i8 %t9, ptr %i
  %t11 = load i8, ptr %s1, align 1
  %t10 = icmp ugt i8 %t11, 3
  br i1 %t10, label %b1, label %b1
b1:
  %t12 = load i16, ptr %j
  %t13 = add i16 %t12, 255
  store i16 %t13, ptr %j
  br label %b2
b2:
  ret void
}
define void @f155(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  store i32 127, ptr %i
  %m0 = alloca i8
  store i8 0, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  %t4 = load i32, ptr %i
  %t5 = trunc i32 %t4 to i8
  %t6 = add i8 %t5, -1
  %t7 = zext i8 %t6 to i32
  store i32 %t7, ptr %i
  call void @use()
  %t9 = load i32, ptr %i
  %t10 = trunc i32 %t9 to i16
  %t11 = sext i16 %t10 to i64
  %t12 = trunc i64 %t11 to i16
  %t8 = icmp slt i16 %t12, 1
  br i1 %t8, label %b3, label %b5
b1:
  %t20 = call i32 @input()
  %t19 = icmp slt i32 %t20, 2
  br i1 %t19, label %b4, label %b4
b2:
  call void @use()
  ret void
b3:
  %t14 = load i32, ptr %i
  %t15 = trunc i32 %t14 to i16
  %t16 = zext i16 %t15 to i64
  %t13 = icmp ugt i64 %t16, 3
  br i1 %t13, label %b4, label %b5
b4:
  %t18 = trunc i32 %a to i16
  %t17 = icmp sgt i16 %t18, 128
  br i1 %t17, label %b2, label %b3
b5:
  ret void
}
define void @f156(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 255
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i64 0, ptr %i
  store i8 127, ptr %j
  store i32 127, ptr %k
  %m0 = alloca i32
  store i32 257, ptr %m0
  %m1 = alloca i8
  store i8 0, ptr %m1
  br label %b0
b0:
  %t6 = load i32, ptr %k
  %t7 = sext i32 %t6 to i64
  %t8 = add i64 %t7, 1
  %t9 = trunc i64 %t8 to i32
  store i32 %t9, ptr %k
  %t10 = load i64, ptr %i
  %t11 = trunc i64 %t10 to i32
  %t12 = add i32 %t11, 255
  %t13 = zext i32 %t12 to i64
  store i64 %t13, ptr %i
  call void @use()
  %t15 = trunc i32 %b to i8
  %t14 = icmp sge i8 %t15, 3
  br i1 %t14, label %b2, label %b3
b1:
  call void @use()
  br label %b3
b2:
  br label %b3
b3:
  call void @use()
  br label %b5
b4:
  %t25 = icmp sge i32 %b, 3
  br i1 %t25, label %b3, label %b3
b5:
  %t16 = load i8, ptr %j
  %t17 = zext i8 %t16 to i64
  %t18 = add i64 %t17, 1
  %t19 = trunc i64 %t18 to i8
  store i8 %t19, ptr %j
  call void @use()
  call void @use()
  %t21 = load i64, ptr %i
  %t22 = trunc i64 %t21 to i16
  %t23 = zext i16 %t22 to i64
  %t24 = trunc i64 %t23 to i8
  %t20 = icmp sge i8 %t24, -1
  br i1 %t20, label %b5, label %b6
b6:
  ret void
}
define void @f157(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i32 0, ptr %i
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i8
  store i8 0, ptr %m1
  br label %b0
b0:
  call void @use()
  %t6 = load i32, ptr %i
  %t7 = add i32 %t6, 2
  store i32 %t7, ptr %i
  %t8 = sext i32 %t7 to i64
  %t9 = trunc i64 %t8 to i16
  %t10 = zext i16 %t9 to i64
  %t11 = load i8, ptr %m1
  %t12 = sext i8 %t11 to i64
  %t5 = icmp eq i64 %t10, %t12
  br i1 %t5, label %b4, label %b3
b1:
  call void @use()
  br label %b4
b2:
  br label %b2
b3:
  %t14 = call i32 @input()
  %t13 = icmp slt i32 %t14, 2
  br i1 %t13, label %b4, label %b4
b4:
  call void @use()
  store i32 2, ptr %i
  ret void
}
define internal void @g158(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i32 -1, ptr %i
  store i8 -1, ptr %j
  store i32 255, ptr %k
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  %t5 = load i32, ptr %i
  %t6 = add i32 %t5, 1
  store i32 %t6, ptr %i
  %t7 = load i32, ptr %k
  %t8 = add i32 %t7, 255
  store i32 %t8, ptr %k
  br label %b1
b1:
  br label %b1
b2:
  call void @use()
  %t9 = load i32, ptr %k
  %t10 = add i32 %t9, 1
  store i32 %t10, ptr %k
  %t12 = load i16, ptr %s1, align 1
  %t13 = zext i16 %t12 to i64
  %t11 = icmp ult i64 %t13, 256
  br i1 %t11, label %b1, label %b2
b3:
  store i32 1, ptr %k
  %t14 = load i32, ptr %i
  %t15 = trunc i32 %t14 to i8
  %t16 = add i8 %t15, -1
  %t17 = sext i8 %t16 to i32
  store i32 %t17, ptr %i
  call void @use()
  ret void
}
define void @f158(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 127
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %b, 0
  store i32 %t4, ptr %s2
  store i32 256, ptr %i
  store i64 -1, ptr %j
  %m0 = alloca i64
  store i64 255, ptr %m0
  br label %b0
b0:
  call void @use()
  %t6 = load i16, ptr %a.addr, align 1
  %t7 = sext i16 %t6 to i64
  %t5 = icmp ugt i64 %t7, 3
  br i1 %t5, label %b4, label %b3
b1:
  call void @g158(i32 2, i32 %a)
  %t20 = load i32, ptr %i
  %t21 = trunc i32 %t20 to i8
  %t22 = add i8 %t21, 1
  %t23 = zext i8 %t22 to i32
  store i32 %t23, ptr %i
  %t25 = load i32, ptr %i
  %t26 = trunc i32 %t25 to i16
  %t27 = zext i16 %t26 to i64
  %t24 = icmp uge i64 %t27, 3
  br i1 %t24, label %b4, label %b4
b2:
  call void @g158(i32 %b, i32 %b)
  %t13 = load i64, ptr %j
  %t14 = add i64 %t13, 3
  store i64 %t14, ptr %j
  %t16 = load i64, ptr %j
  %t17 = load i64, ptr %m0
  %t15 = icmp sle i64 %t16, %t17
  br i1 %t15, label %b3, label %b4
b3:
  %t9 = call i32 @input()
  %t8 = icmp slt i32 %t9, 1
  br i1 %t8, label %b6, label %b6
b4:
  %t10 = load i64, ptr %j
  %t11 = add i64 %t10, 2
  store i64 %t11, ptr %j
  %t12 = load i64, ptr %j
  br label %b2
b5:
  br label %b6
b6:
  call void @g158(i32 256, i32 1)
  %t18 = load i64, ptr %j
  %t19 = add i64 %t18, 2
  store i64 %t19, ptr %j
  ret void
}
define internal void @g159(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i8 0, ptr %i
  store i32 255, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  call void @use()
  %t6 = load i32, ptr %j
  %t7 = zext i32 %t6 to i64
  %t5 = icmp sgt i64 255, %t7
  br i1 %t5, label %b4, label %b4
b1:
  br label %b2
b2:
  br label %b2
b3:
  %t13 = call i32 @input()
  %t12 = icmp slt i32 %t13, 1
  br i1 %t12, label %b3, label %b1
b4:
  %t8 = load i8, ptr %i
  %t9 = sext i8 %t8 to i32
  %t10 = add i32 %t9, 1
  %t11 = trunc i32 %t10 to i8
  store i8 %t11, ptr %i
  call void @use()
  ret void
}
define void @f159(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 1
  store i32 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 256
  store i32 %t4, ptr %s2
  store i8 -1, ptr %i
  store i8 -1, ptr %j
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i8
  store i8 2, ptr %m1
  br label %b0
b0:
  %t5 = load i8, ptr %i
  %t6 = sext i8 %t5 to i32
  %t7 = add i32 %t6, 1
  %t8 = trunc i32 %t7 to i8
  store i8 %t8, ptr %i
  br label %b2
b1:
  store i8 2, ptr %j
  %t16 = load i8, ptr %j
  %t17 = sext i8 %t16 to i16
  %t18 = load i32, ptr %m0
  %t19 = trunc i32 %t18 to i16
  %t15 = icmp sgt i16 %t17, %t19
  br i1 %t15, label %b2, label %b3
b2:
  %t9 = load i8, ptr %j
  %t10 = zext i8 %t9 to i32
  %t11 = add i32 %t10, 1
  %t12 = trunc i32 %t11 to i8
  store i8 %t12, ptr %j
  call void @use()
  store i8 0, ptr %j
  %t14 = load i8, ptr %i
  %t13 = icmp sge i8 %t14, 1
  br i1 %t13, label %b3, label %b2
b3:
  ret void
}
define void @f160(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 0
  store i32 %t3, ptr %s1
  store i8 0, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i16
  store i16 2, ptr %m1
  br label %b0
b0:
  call void @use()
  %t4 = load i8, ptr %i
  %t5 = zext i8 %t4 to i64
  %t6 = add i64 %t5, 255
  %t7 = trunc i64 %t6 to i8
  store i8 %t7, ptr %i
  store i8 1, ptr %i
  br label %b1
b1:
  call void @use()
  call void @use()
  br label %b1
b2:
  call void @use()
  ret void
}
define void @f161(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i16 254, ptr %i
  store i32 2, ptr %j
  %m0 = alloca i64
  store i64 256, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  %t4 = load i32, ptr %j
  %t5 = trunc i32 %t4 to i8
  %t6 = add i8 %t5, 3
  %t7 = sext i8 %t6 to i32
  store i32 %t7, ptr %j
  %t8 = trunc i32 %t7 to i16
  %t9 = trunc i16 %t8 to i8
  %t10 = sext i8 %t9 to i16
  %t11 = load i64, ptr %m0
  %t12 = trunc i64 %t11 to i16
  %t3 = icmp ugt i16 %t10, %t12
  br i1 %t3, label %b4, label %b6
b1:
  call void @use()
  call void @use()
  ret void
b2:
  store i16 1, ptr %i
  call void @use()
  %t22 = load i16, ptr %i
  %t24 = load i16, ptr %i
  %t25 = sext i16 %t24 to i32
  %t26 = zext i32 %t25 to i64
  %t27 = trunc i64 %t26 to i8
  %t23 = icmp sle i8 1, %t27
  br i1 %t23, label %b3, label %b6
b3:
  call void @use()
  call void @use()
  %t29 = call i32 @input()
  %t28 = icmp slt i32 %t29, 3
  br i1 %t28, label %b6, label %b4
b4:
  call void @use()
  %t14 = load i16, ptr %i
  %t15 = sext i16 %t14 to i32
  %t16 = trunc i32 %t15 to i8
  %t17 = sext i8 %t16 to i64
  %t13 = icmp ule i64 0, %t17
  br i1 %t13, label %b5, label %b5
b5:
  %t18 = load i32, ptr %j
  call void @use()
  call void @use()
  %t20 = load i16, ptr %i
  %t21 = sext i16 %t20 to i32
  %t19 = icmp uge i32 %t21, 255
  br i1 %t19, label %b1, label %b6
b6:
  call void @use()
  call void @use()
  ret void
}
define void @f162(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 0
  store i32 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %b, 127
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i32 255, ptr %i
  store i64 256, ptr %j
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  %t6 = load i64, ptr %j
  %t7 = add i64 %t6, 1
  store i64 %t7, ptr %j
  call void @use()
  %t9 = load i64, ptr %j
  %t10 = trunc i64 %t9 to i8
  %t8 = icmp ne i8 %t10, 1
  br i1 %t8, label %b2, label %b2
b1:
  call void @use()
  %t11 = load i64, ptr %j
  %t13 = load i64, ptr %j
  %t14 = load i8, ptr %m0
  %t15 = zext i8 %t14 to i64
  %t12 = icmp sgt i64 %t13, %t15
  br i1 %t12, label %b2, label %b2
b2:
  ret void
}
define void @f163(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 255
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 0
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i8 0, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i16
  store i16 257, ptr %m1
  br label %b0
b0:
  %t6 = load i8, ptr %i
  store i8 1, ptr %i
  %t7 = icmp ugt i32 %b, 0
  br i1 %t7, label %b5, label %b6
b1:
  br label %b3
b2:
  br label %b6
b3:
  call void @use()
  %t11 = load i8, ptr %i
  %t10 = icmp sge i8 %t11, 1
  br i1 %t10, label %b7, label %b7
b4:
  br label %b3
b5:
  call void @use()
  ret void
b6:
  call void @use()
  %t8 = load i8, ptr %i
  %t9 = add i8 %t8, 1
  store i8 %t9, ptr %i
  br label %b6
b7:
  store i8 0, ptr %i
  ret void
}
define void @f164(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i16 0, ptr %i
  %m0 = alloca i64
  store i64 3, ptr %m0
  br label %b0
b0:
  call void @use()
  store i16 1, ptr %i
  %t4 = call i32 @input()
  %t3 = icmp slt i32 %t4, 3
  br i1 %t3, label %b2, label %b1
b1:
  %t5 = load i16, ptr %i
  %t6 = zext i16 %t5 to i64
  %t7 = add i64 %t6, 256
  %t8 = trunc i64 %t7 to i16
  store i16 %t8, ptr %i
  br label %b2
b2:
  store i16 0, ptr %i
  call void @use()
  ret void
}
define internal void @g165(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %a, 127
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i16 127, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  %t7 = load i16, ptr %i
  store i16 2, ptr %i
  %t8 = load i16, ptr %i
  %t9 = trunc i16 %t8 to i8
  %t10 = add i8 %t9, 3
  %t11 = zext i8 %t10 to i16
  store i16 %t11, ptr %i
  %t13 = load i16, ptr %i
  %t14 = sext i16 %t13 to i32
  %t15 = load i8, ptr %m0
  %t16 = sext i8 %t15 to i32
  %t12 = icmp ugt i32 %t16, %t14
  br i1 %t12, label %b1, label %b1
b1:
  br label %b2
b2:
  ret void
}
define void @f165(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %a, 256
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i32 -1, ptr %i
  %m0 = alloca i16
  store i16 256, ptr %m0
  br label %b0
b0:
  %t7 = load i32, ptr %i
  call void @g165(i32 256, i32 1)
  %t9 = call i32 @input()
  %t8 = icmp slt i32 %t9, 2
  br i1 %t8, label %b2, label %b2
b1:
  %t10 = load i32, ptr %i
  %t11 = add i32 %t10, 2
  store i32 %t11, ptr %i
  call void @use()
  %t13 = load i16, ptr %s2, align 1
  %t14 = zext i16 %t13 to i64
  %t15 = trunc i64 %t14 to i32
  %t16 = trunc i32 %t15 to i8
  %t12 = icmp ugt i8 %t16, -128
  br i1 %t12, label %b2, label %b2
b2:
  ret void
}
define internal void @g166(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  store i16 127, ptr %i
  store i32 127, ptr %j
  %m0 = alloca i64
  store i64 257, ptr %m0
  br label %b0
b0:
  store i32 2, ptr %j
  call void @use()
  %t3 = load i32, ptr %a.addr, align 1
  %t2 = icmp ne i32 %t3, 2
  br i1 %t2, label %b2, label %b1
b1:
  call void @use()
  %t5 = load i32, ptr %j
  %t6 = zext i32 %t5 to i64
  %t7 = trunc i64 %t6 to i8
  %t8 = sext i8 %t7 to i32
  %t4 = icmp slt i32 %t8, 3
  br i1 %t4, label %b2, label %b1
b2:
  %t9 = load i16, ptr %i
  %t10 = zext i16 %t9 to i64
  %t11 = add i64 %t10, 256
  %t12 = trunc i64 %t11 to i16
  store i16 %t12, ptr %i
  %t13 = load i32, ptr %j
  %t14 = add i32 %t13, 3
  store i32 %t14, ptr %j
  ret void
}
define void @f166(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 256
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i32 256, ptr %i
  store i32 255, ptr %j
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i32
  store i32 257, ptr %m1
  br label %b0
b0:
  %t7 = load i32, ptr %i
  %t8 = sext i32 %t7 to i64
  %t9 = add i64 %t8, 255
  %t10 = trunc i64 %t9 to i32
  store i32 %t10, ptr %i
  %t6 = icmp slt i64 %t9, 254
  br i1 %t6, label %b5, label %b4
b1:
  %t21 = load i32, ptr %i
  %t20 = icmp ugt i32 %t21, 4
  br i1 %t20, label %b2, label %b3
b2:
  call void @use()
  %t22 = load i32, ptr %j
  br label %b3
b3:
  %t24 = load i32, ptr %j
  %t25 = add i32 %t24, 1
  store i32 %t25, ptr %j
  %t26 = trunc i32 %t25 to i8
  %t27 = zext i8 %t26 to i64
  %t28 = trunc i64 %t27 to i32
  %t23 = icmp sgt i32 %t28, 3
  br i1 %t23, label %b4, label %b3
b4:
  call void @use()
  %t11 = load i32, ptr %i
  %t12 = add i32 %t11, 256
  store i32 %t12, ptr %i
  %t14 = load i32, ptr %a.addr, align 1
  %t15 = sext i32 %t14 to i64
  %t16 = trunc i64 %t15 to i32
  %t17 = trunc i32 %t16 to i16
  %t13 = icmp ult i16 %t17, 0
  br i1 %t13, label %b5, label %b5
b5:
  call void @use()
  store i32 0, ptr %i
  %t18 = load i32, ptr %i
  %t19 = add i32 %t18, 1
  store i32 %t19, ptr %i
  ret void
}
define internal void @g167(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i64
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 127, ptr %i
  store i64 0, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t4 = load i64, ptr %j
  %t5 = add i64 %t4, 1
  store i64 %t5, ptr %j
  %t6 = trunc i64 %t5 to i16
  %t7 = sext i16 %t6 to i32
  %t8 = load i32, ptr %m0
  %t3 = icmp uge i32 %t7, %t8
  br i1 %t3, label %b2, label %b2
b1:
  br label %b2
b2:
  br label %b5
b3:
  %t17 = icmp ugt i32 %b, 256
  br i1 %t17, label %b6, label %b6
b4:
  %t18 = icmp ugt i32 %b, 127
  br i1 %t18, label %b7, label %b3
b5:
  %t9 = load i32, ptr %i
  %t10 = add i32 %t9, 1
  store i32 %t10, ptr %i
  %t12 = load i32, ptr %k
  %t11 = icmp ule i32 %t12, 2
  br i1 %t11, label %b7, label %b6
b6:
  %t14 = zext i32 %b to i64
  %t13 = icmp ugt i64 %t14, 256
  br i1 %t13, label %b7, label %b2
b7:
  %t15 = load i32, ptr %k
  %t16 = add i32 %t15, 1
  store i32 %t16, ptr %k
  ret void
}
define void @f167(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 127
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 1
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i8 0, ptr %i
  store i32 256, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  br label %b3
b1:
  %t6 = load i32, ptr %j
  %t7 = add i32 %t6, 256
  store i32 %t7, ptr %j
  %t8 = load i8, ptr %i
  %t9 = add i8 %t8, 0
  store i8 %t9, ptr %i
  %t11 = load i32, ptr %s0, align 1
  %t12 = trunc i32 %t11 to i8
  %t13 = zext i8 %t12 to i16
  %t14 = zext i16 %t13 to i64
  %t10 = icmp ne i64 %t14, 128
  br i1 %t10, label %b2, label %b3
b2:
  br label %b3
b3:
  call void @g167(i32 2, i32 %b)
  call void @g167(i32 255, i32 2)
  ret void
}
define void @f168(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 256, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  %t3 = icmp uge i32 %b, 3
  br i1 %t3, label %b3, label %b3
b1:
  %t13 = load i8, ptr %s0, align 1
  %t14 = zext i8 %t13 to i16
  %t15 = sext i16 %t14 to i32
  %t16 = trunc i32 %t15 to i8
  %t12 = icmp slt i8 %t16, -1
  br i1 %t12, label %b1, label %b4
b2:
  %t18 = load i32, ptr %i
  %t19 = trunc i32 %t18 to i8
  %t17 = icmp uge i8 1, %t19
  br i1 %t17, label %b5, label %b3
b3:
  %t5 = load i32, ptr %i
  %t6 = zext i32 %t5 to i64
  %t7 = load i32, ptr %m1
  %t8 = sext i32 %t7 to i64
  %t4 = icmp sle i64 %t8, %t6
  br i1 %t4, label %b5, label %b4
b4:
  %t9 = load i32, ptr %i
  %t10 = add i32 %t9, 256
  store i32 %t10, ptr %i
  %t11 = icmp uge i32 %b, 3
  br i1 %t11, label %b5, label %b5
b5:
  store i32 0, ptr %i
  ret void
}
define internal void @g169(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 1
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i8 0, ptr %i
  %m0 = alloca i8
  store i8 3, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  %t7 = load i8, ptr %i
  %t8 = add i8 %t7, 0
  store i8 %t8, ptr %i
  call void @use()
  %t10 = load i16, ptr %s1, align 1
  %t9 = icmp sle i16 %t10, 2
  br i1 %t9, label %b2, label %b2
b1:
  call void @use()
  br label %b1
b2:
  ret void
}
define void @f169(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %b, 0
  store i32 %t5, ptr %s2
  store i8 0, ptr %i
  store i8 0, ptr %j
  store i32 2, ptr %k
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  %t6 = load i32, ptr %k
  br label %b1
b1:
  %t7 = load i8, ptr %i
  %t9 = trunc i32 %a to i16
  %t8 = icmp sle i16 %t9, 0
  br i1 %t8, label %b3, label %b6
b2:
  br label %b2
b3:
  call void @use()
  %t10 = load i8, ptr %i
  %t11 = add i8 %t10, 1
  store i8 %t11, ptr %i
  call void @use()
  br label %b4
b4:
  call void @use()
  %t20 = load i32, ptr %k
  %t21 = sext i32 %t20 to i64
  %t19 = icmp ugt i64 3, %t21
  br i1 %t19, label %b1, label %b6
b5:
  %t23 = trunc i32 %a to i16
  %t24 = trunc i16 %t23 to i8
  %t22 = icmp sle i8 %t24, 0
  br i1 %t22, label %b6, label %b1
b6:
  %t12 = load i32, ptr %k
  %t13 = add i32 %t12, 255
  store i32 %t13, ptr %k
  call void @g169(i32 1, i32 %b)
  %t15 = load i8, ptr %i
  %t16 = sext i8 %t15 to i64
  %t17 = load i32, ptr %m0
  %t18 = zext i32 %t17 to i64
  %t14 = icmp sgt i64 %t18, %t16
  br i1 %t14, label %b7, label %b7
b7:
  call void @g169(i32 3, i32 1)
  store i8 0, ptr %i
  ret void
}
define internal void @g170(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 1
  store i32 %t2, ptr %s1
  %s2 = alloca i16
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s2
  store i32 127, ptr %i
  store i16 127, ptr %j
  %m0 = alloca i16
  store i16 1, ptr %m0
  %m1 = alloca i16
  store i16 3, ptr %m1
  br label %b0
b0:
  call void @use()
  call void @use()
  br label %b1
b1:
  %t5 = load i16, ptr %j
  call void @use()
  call void @use()
  %t7 = call i32 @input()
  %t6 = icmp slt i32 %t7, 1
  br i1 %t6, label %b3, label %b3
b2:
  %t13 = load i32, ptr %i
  %t14 = zext i32 %t13 to i64
  %t15 = add i64 %t14, 1
  %t16 = trunc i64 %t15 to i32
  store i32 %t16, ptr %i
  call void @use()
  %t17 = icmp eq i32 %a, 127
  br i1 %t17, label %b3, label %b5
b3:
  %t9 = load i32, ptr %a.addr, align 1
  %t10 = zext i32 %t9 to i64
  %t8 = icmp sge i64 %t10, 3
  br i1 %t8, label %b1, label %b4
b4:
  call void @use()
  %t12 = call i32 @input()
  %t11 = icmp slt i32 %t12, 2
  br i1 %t11, label %b5, label %b5
b5:
  ret void
}
define void @f170(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 1
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i8 -2, ptr %i
  %m0 = alloca i16
  store i16 257, ptr %m0
  %m1 = alloca i16
  store i16 3, ptr %m1
  br label %b0
b0:
  %t7 = load i8, ptr %i
  %t8 = sext i8 %t7 to i32
  %t9 = add i32 %t8, 1
  %t10 = trunc i32 %t9 to i8
  store i8 %t10, ptr %i
  br label %b3
b1:
  store i8 0, ptr %i
  %t19 = load i8, ptr %i
  %t20 = sext i8 %t19 to i32
  %t21 = trunc i32 %t20 to i8
  %t22 = load i16, ptr %m0
  %t23 = trunc i16 %t22 to i8
  %t18 = icmp sge i8 %t21, %t23
  br i1 %t18, label %b3, label %b2
b2:
  %t25 = load i32, ptr %a.addr, align 1
  %t26 = sext i32 %t25 to i64
  %t27 = trunc i64 %t26 to i32
  %t24 = icmp ne i32 %t27, 128
  br i1 %t24, label %b1, label %b5
b3:
  %t12 = load i8, ptr %i
  %t13 = sext i8 %t12 to i64
  %t14 = trunc i64 %t13 to i8
  %t15 = sext i8 %t14 to i64
  %t16 = load i16, ptr %m0
  %t17 = zext i16 %t16 to i64
  %t11 = icmp slt i64 %t17, %t15
  br i1 %t11, label %b4, label %b1
b4:
  %t29 = load i32, ptr %a.addr, align 1
  %t30 = sext i32 %t29 to i64
  %t31 = trunc i64 %t30 to i32
  %t28 = icmp ne i32 %t31, 128
  br i1 %t28, label %b2, label %b5
b5:
  ret void
}
define void @f171(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %k = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %b, 255
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i64 1, ptr %i
  store i32 0, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i64
  store i64 2, ptr %m1
  br label %b0
b0:
  call void @use()
  %t7 = load i32, ptr %j
  %t8 = add i32 %t7, 256
  store i32 %t8, ptr %j
  br label %b2
b1:
  br label %b2
b2:
  ret void
}
define internal void @g172(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  store i8 0, ptr %i
  %m0 = alloca i16
  store i16 3, ptr %m0
  %m1 = alloca i16
  store i16 3, ptr %m1
  br label %b0
b0:
  %t2 = load i8, ptr %i
  call void @use()
  br label %b3
b1:
  store i8 0, ptr %i
  %t9 = icmp sgt i32 %b, 255
  br i1 %t9, label %b3, label %b1
b2:
  call void @use()
  store i8 2, ptr %i
  call void @use()
  br label %b7
b3:
  %t3 = load i8, ptr %i
  %t4 = sext i8 %t3 to i32
  %t5 = add i32 %t4, 1
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %i
  %t7 = icmp sgt i32 %b, 255
  br i1 %t7, label %b5, label %b2
b4:
  call void @use()
  %t11 = call i32 @input()
  %t10 = icmp slt i32 %t11, 3
  br i1 %t10, label %b7, label %b3
b5:
  %t8 = icmp sgt i32 %b, 255
  br i1 %t8, label %b6, label %b7
b6:
  ret void
b7:
  ret void
}
define void @f172(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i8 0, ptr %i
  %m0 = alloca i32
  store i32 1, ptr %m0
  br label %b0
b0:
  %t4 = load i32, ptr %a.addr, align 1
  %t5 = trunc i32 %t4 to i8
  %t3 = icmp ule i8 %t5, 0
  br i1 %t3, label %b5, label %b2
b1:
  %t12 = load i8, ptr %i
  %t13 = zext i8 %t12 to i64
  %t11 = icmp uge i64 %t13, 2
  br i1 %t11, label %b5, label %b4
b2:
  %t7 = call i32 @input()
  %t6 = icmp slt i32 %t7, 2
  br i1 %t6, label %b1, label %b2
b3:
  call void @use()
  %t15 = load i8, ptr %i
  %t16 = zext i8 %t15 to i32
  %t17 = load i32, ptr %m0
  %t14 = icmp slt i32 %t16, %t17
  br i1 %t14, label %b5, label %b7
b4:
  store i8 2, ptr %i
  br label %b2
b5:
  %t8 = load i8, ptr %i
  %t9 = load i8, ptr %i
  %t10 = add i8 %t9, 1
  store i8 %t10, ptr %i
  call void @g172(i32 1, i32 %a)
  br label %b7
b6:
  call void @g172(i32 255, i32 2)
  br label %b1
b7:
  call void @use()
  ret void
}
define void @f173(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 0
  store i32 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 0
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i16 0, ptr %i
  %m0 = alloca i8
  store i8 -1, ptr %m0
  br label %b0
b0:
  store i16 0, ptr %i
  br label %b2
b1:
  ret void
b2:
  %t6 = load i16, ptr %i
  %t7 = zext i16 %t6 to i32
  %t8 = add i32 %t7, 255
  %t9 = trunc i32 %t8 to i16
  store i16 %t9, ptr %i
  br label %b5
b3:
  call void @use()
  br label %b1
b4:
  call void @use()
  %t11 = load i16, ptr %i
  %t12 = trunc i16 %t11 to i8
  %t13 = zext i8 %t12 to i16
  %t10 = icmp ult i16 2, %t13
  br i1 %t10, label %b3, label %b5
b5:
  ret void
}
define void @f174(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 256
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i8 0, ptr %i
  store i8 -1, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i32
  store i32 1, ptr %m0
  %m1 = alloca i16
  store i16 256, ptr %m1
  br label %b0
b0:
  %t4 = load i8, ptr %i
  %t5 = sext i8 %t4 to i32
  %t6 = add i32 %t5, 1
  %t7 = trunc i32 %t6 to i8
  store i8 %t7, ptr %i
  %t9 = load i8, ptr %j
  %t10 = zext i8 %t9 to i16
  %t8 = icmp ugt i16 255, %t10
  br i1 %t8, label %b5, label %b7
b1:
  %t25 = load i8, ptr %j
  %t27 = load i16, ptr %s1, align 1
  %t26 = icmp slt i16 %t27, 0
  br i1 %t26, label %b6, label %b5
b2:
  call void @use()
  call void @use()
  %t29 = load i8, ptr %j
  %t28 = icmp sle i8 %t29, 3
  br i1 %t28, label %b2, label %b2
b3:
  store i8 1, ptr %j
  br label %b5
b4:
  %t17 = load i8, ptr %k
  %t18 = zext i8 %t17 to i32
  %t19 = add i32 %t18, 2
  %t20 = trunc i32 %t19 to i8
  store i8 %t20, ptr %k
  %t21 = load i8, ptr %j
  %t22 = add i8 %t21, 1
  store i8 %t22, ptr %j
  %t24 = load i8, ptr %k
  %t23 = icmp ult i8 4, %t24
  br i1 %t23, label %b6, label %b5
b5:
  %t12 = load i8, ptr %k
  %t13 = zext i8 %t12 to i32
  %t11 = icmp sgt i32 %t13, 3
  br i1 %t11, label %b7, label %b6
b6:
  call void @use()
  call void @use()
  %t15 = load i8, ptr %j
  %t16 = sext i8 %t15 to i64
  %t14 = icmp ne i64 %t16, 257
  br i1 %t14, label %b4, label %b7
b7:
  ret void
}
define void @f175(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 255
  store i32 %t1, ptr %s0
  store i8 0, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i32
  store i32 256, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  %t2 = load i8, ptr %i
  %t3 = sext i8 %t2 to i32
  %t4 = add i32 %t3, 3
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %i
  %t7 = load i32, ptr %a.addr, align 1
  %t6 = icmp slt i32 %t7, 0
  br i1 %t6, label %b3, label %b3
b1:
  %t15 = load i32, ptr %a.addr, align 1
  %t14 = icmp slt i32 %t15, 0
  br i1 %t14, label %b4, label %b5
b2:
  call void @use()
  %t13 = load i32, ptr %a.addr, align 1
  %t12 = icmp slt i32 %t13, 0
  br i1 %t12, label %b3, label %b2
b3:
  call void @use()
  %t8 = load i8, ptr %i
  %t9 = add i8 %t8, 2
  store i8 %t9, ptr %i
  %t11 = load i32, ptr %a.addr, align 1
  %t10 = icmp slt i32 %t11, 0
  br i1 %t10, label %b5, label %b2
b4:
  store i8 1, ptr %j
  %t16 = load i8, ptr %j
  %t17 = add i8 %t16, 2
  store i8 %t17, ptr %j
  %t19 = load i8, ptr %j
  %t20 = sext i8 %t19 to i64
  %t18 = icmp ugt i64 %t20, 257
  br i1 %t18, label %b5, label %b2
b5:
  call void @use()
  store i8 0, ptr %i
  ret void
}
define void @f176(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i16 2, ptr %i
  %m0 = alloca i32
  store i32 3, ptr %m0
  %m1 = alloca i64
  store i64 256, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b1
b1:
  br label %b4
b2:
  call void @use()
  call void @use()
  %t8 = load i16, ptr %i
  %t9 = trunc i16 %t8 to i8
  %t10 = sext i8 %t9 to i32
  %t11 = load i32, ptr %m0
  %t7 = icmp sle i32 %t10, %t11
  br i1 %t7, label %b4, label %b4
b3:
  %t12 = load i16, ptr %i
  %t13 = trunc i16 %t12 to i8
  %t14 = add i8 %t13, 3
  %t15 = sext i8 %t14 to i16
  store i16 %t15, ptr %i
  %t17 = call i32 @input()
  %t16 = icmp slt i32 %t17, 3
  br i1 %t16, label %b4, label %b4
b4:
  store i16 0, ptr %i
  call void @use()
  %t5 = load i16, ptr %i
  %t6 = add i16 %t5, 1
  store i16 %t6, ptr %i
  ret void
}
define void @f177(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 256
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i32 0, ptr %i
  store i32 -1, ptr %j
  store i32 254, ptr %k
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  %t4 = load i32, ptr %i
  %t5 = trunc i32 %t4 to i8
  %t6 = add i8 %t5, 2
  %t7 = sext i8 %t6 to i32
  store i32 %t7, ptr %i
  br label %b1
b1:
  call void @use()
  call void @use()
  br label %b2
b2:
  %t8 = load i32, ptr %j
  %t9 = add i32 %t8, 255
  store i32 %t9, ptr %j
  %t11 = load i32, ptr %k
  %t12 = trunc i32 %t11 to i8
  %t13 = sext i8 %t12 to i32
  %t14 = zext i32 %t13 to i64
  %t10 = icmp ult i64 257, %t14
  br i1 %t10, label %b7, label %b7
b3:
  call void @use()
  %t16 = load i32, ptr %j
  %t17 = trunc i32 %t16 to i16
  %t18 = zext i16 %t17 to i32
  %t15 = icmp eq i32 %t18, 1
  br i1 %t15, label %b7, label %b6
b4:
  call void @use()
  br label %b2
b5:
  call void @use()
  call void @use()
  call void @use()
  %t20 = load i32, ptr %s0, align 1
  %t19 = icmp slt i32 %t20, 3
  br i1 %t19, label %b7, label %b6
b6:
  %t21 = load i32, ptr %k
  %t22 = add i32 %t21, 1
  store i32 %t22, ptr %k
  %t24 = load i32, ptr %k
  %t25 = trunc i32 %t24 to i8
  %t26 = sext i8 %t25 to i64
  %t23 = icmp uge i64 254, %t26
  br i1 %t23, label %b7, label %b2
b7:
  call void @use()
  ret void
}
define void @f178(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %a, 1
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i8 1, ptr %i
  store i8 2, ptr %j
  %m0 = alloca i16
  store i16 255, ptr %m0
  br label %b0
b0:
  call void @use()
  %t7 = load i8, ptr %j
  %t8 = add i8 %t7, 1
  store i8 %t8, ptr %j
  %t10 = call i32 @input()
  %t9 = icmp slt i32 %t10, 2
  br i1 %t9, label %b2, label %b2
b1:
  %t14 = load i8, ptr %j
  %t15 = sext i8 %t14 to i64
  %t16 = trunc i64 %t15 to i32
  %t17 = trunc i32 %t16 to i16
  %t13 = icmp slt i16 256, %t17
  br i1 %t13, label %b2, label %b2
b2:
  %t11 = load i8, ptr %i
  %t12 = add i8 %t11, 1
  store i8 %t12, ptr %i
  ret void
}
define internal void @g179(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 256
  store i32 %t2, ptr %s1
  %s2 = alloca i32
  %t3 = add i32 %b, 255
  store i32 %t3, ptr %s2
  store i8 -1, ptr %i
  %m0 = alloca i32
  store i32 256, ptr %m0
  br label %b0
b0:
  %t4 = load i8, ptr %i
  %t5 = sext i8 %t4 to i64
  %t6 = add i64 %t5, 256
  %t7 = trunc i64 %t6 to i8
  store i8 %t7, ptr %i
  %t8 = load i8, ptr %i
  %t9 = add i8 %t8, 2
  store i8 %t9, ptr %i
  %t11 = load i8, ptr %i
  %t12 = zext i8 %t11 to i32
  %t13 = trunc i32 %t12 to i16
  %t14 = load i32, ptr %m0
  %t15 = trunc i32 %t14 to i16
  %t10 = icmp eq i16 %t13, %t15
  br i1 %t10, label %b1, label %b2
b1:
  %t16 = load i8, ptr %i
  %t18 = load i8, ptr %s2, align 1
  %t17 = icmp ugt i8 %t18, 3
  br i1 %t17, label %b3, label %b2
b2:
  call void @use()
  call void @use()
  store i8 0, ptr %i
  %t20 = call i32 @input()
  %t19 = icmp slt i32 %t20, 3
  br i1 %t19, label %b5, label %b5
b3:
  %t21 = load i8, ptr %i
  br label %b4
b4:
  call void @use()
  %t23 = sext i32 %a to i64
  %t22 = icmp ugt i64 %t23, 256
  br i1 %t22, label %b5, label %b5
b5:
  call void @use()
  ret void
}
define void @f179(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i64
  %k = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 256
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %b, 0
  store i32 %t5, ptr %s2
  store i32 256, ptr %i
  store i64 2, ptr %j
  store i32 2, ptr %k
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  %t6 = load i64, ptr %j
  %t7 = add i64 %t6, 1
  store i64 %t7, ptr %j
  call void @g179(i32 256, i32 %b)
  %t9 = load i32, ptr %a.addr, align 1
  %t8 = icmp eq i32 %t9, 3
  br i1 %t8, label %b2, label %b1
b1:
  call void @g179(i32 0, i32 0)
  br label %b7
b2:
  %t11 = load i32, ptr %a.addr, align 1
  %t10 = icmp eq i32 %t11, 3
  br i1 %t10, label %b3, label %b5
b3:
  call void @use()
  br label %b1
b4:
  %t12 = load i32, ptr %k
  %t14 = load i32, ptr %i
  %t15 = zext i32 %t14 to i64
  %t16 = load i8, ptr %m0
  %t17 = sext i8 %t16 to i64
  %t13 = icmp uge i64 %t15, %t17
  br i1 %t13, label %b4, label %b7
b5:
  br label %b3
b6:
  call void @use()
  %t18 = load i32, ptr %k
  %t19 = sext i32 %t18 to i64
  %t20 = add i64 %t19, 1
  %t21 = trunc i64 %t20 to i32
  store i32 %t21, ptr %k
  br label %b1
b7:
  store i32 0, ptr %k
  ret void
}
define internal void @g180(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %b, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 255
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %b, 255
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i16 127, ptr %i
  %m0 = alloca i32
  store i32 255, ptr %m0
  %m1 = alloca i8
  store i8 2, ptr %m1
  br label %b0
b0:
  %t7 = load i16, ptr %i
  %t6 = icmp sgt i16 %t7, 3
  br i1 %t6, label %b2, label %b5
b1:
  call void @use()
  %t17 = call i32 @input()
  %t16 = icmp slt i32 %t17, 2
  br i1 %t16, label %b7, label %b7
b2:
  call void @use()
  call void @use()
  %t9 = load i8, ptr %s1, align 1
  %t8 = icmp sge i8 %t9, 1
  br i1 %t8, label %b6, label %b7
b3:
  call void @use()
  %t21 = load i16, ptr %i
  %t22 = sext i16 %t21 to i64
  %t23 = load i32, ptr %m0
  %t24 = zext i32 %t23 to i64
  %t20 = icmp uge i64 %t22, %t24
  br i1 %t20, label %b5, label %b3
b4:
  br label %b5
b5:
  call void @use()
  %t11 = load i8, ptr %s1, align 1
  %t10 = icmp sge i8 %t11, 1
  br i1 %t10, label %b7, label %b1
b6:
  %t19 = load i32, ptr %a.addr, align 1
  %t18 = icmp slt i32 %t19, 128
  br i1 %t18, label %b7, label %b7
b7:
  call void @use()
  %t12 = load i16, ptr %i
  %t13 = trunc i16 %t12 to i8
  %t14 = add i8 %t13, 2
  %t15 = zext i8 %t14 to i16
  store i16 %t15, ptr %i
  ret void
}
define void @f180(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 254, ptr %i
  %m0 = alloca i32
  store i32 1, ptr %m0
  br label %b0
b0:
  store i32 0, ptr %i
  %t3 = load i32, ptr %i
  %t4 = add i32 %t3, 256
  store i32 %t4, ptr %i
  br label %b4
b1:
  call void @use()
  %t12 = load i32, ptr %i
  %t13 = trunc i32 %t12 to i16
  %t14 = load i32, ptr %m0
  %t15 = trunc i32 %t14 to i16
  %t11 = icmp sle i16 %t15, %t13
  br i1 %t11, label %b6, label %b7
b2:
  %t16 = load i32, ptr %i
  %t18 = zext i32 %b to i64
  %t19 = trunc i64 %t18 to i32
  %t20 = trunc i32 %t19 to i8
  %t17 = icmp ult i8 %t20, 127
  br i1 %t17, label %b3, label %b3
b3:
  %t22 = load i32, ptr %i
  %t23 = trunc i32 %t22 to i8
  %t24 = zext i8 %t23 to i64
  %t21 = icmp ule i64 %t24, 2
  br i1 %t21, label %b5, label %b7
b4:
  %t6 = load i16, ptr %s0, align 1
  %t7 = sext i16 %t6 to i32
  %t8 = trunc i32 %t7 to i8
  %t9 = sext i8 %t8 to i16
  %t5 = icmp sle i16 %t9, 256
  br i1 %t5, label %b7, label %b6
b5:
  call void @use()
  store i32 1, ptr %i
  %t26 = load i32, ptr %i
  %t27 = load i32, ptr %m0
  %t25 = icmp slt i32 %t26, %t27
  br i1 %t25, label %b7, label %b7
b6:
  call void @g180(i32 255, i32 3)
  br label %b6
b7:
  %t10 = load i32, ptr %i
  ret void
}
define internal void @g181(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 127
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %b, 256
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i8 -1, ptr %i
  store i8 -1, ptr %j
  store i32 -1, ptr %k
  %m0 = alloca i8
  store i8 0, ptr %m0
  %m1 = alloca i32
  store i32 256, ptr %m1
  br label %b0
b0:
  call void @use()
  %t8 = trunc i32 %a to i8
  %t9 = sext i8 %t8 to i32
  %t7 = icmp eq i32 %t9, 128
  br i1 %t7, label %b2, label %b1
b1:
  %t10 = load i8, ptr %j
  %t11 = sext i8 %t10 to i32
  %t12 = add i32 %t11, 256
  %t13 = trunc i32 %t12 to i8
  store i8 %t13, ptr %j
  call void @use()
  br label %b2
b2:
  %t14 = load i8, ptr %i
  %t15 = add i8 %t14, 1
  store i8 %t15, ptr %i
  br label %b1
b3:
  call void @use()
  ret void
}
define void @f181(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 1
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i32 255, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i32
  store i32 1, ptr %m0
  %m1 = alloca i8
  store i8 2, ptr %m1
  br label %b0
b0:
  call void @use()
  %t8 = load i32, ptr %i
  %t9 = trunc i32 %t8 to i8
  %t10 = add i8 %t9, 1
  %t11 = sext i8 %t10 to i32
  store i32 %t11, ptr %i
  %t12 = zext i32 %t11 to i64
  %t13 = trunc i64 %t12 to i32
  %t14 = trunc i32 %t13 to i8
  %t7 = icmp ult i8 %t14, -1
  br i1 %t7, label %b1, label %b2
b1:
  call void @use()
  br label %b2
b2:
  %t15 = load i8, ptr %j
  %t17 = load i8, ptr %j
  %t16 = icmp ult i8 2, %t17
  br i1 %t16, label %b1, label %b3
b3:
  ret void
}
define void @f182(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 255
  store i32 %t3, ptr %s1
  store i32 255, ptr %i
  store i8 -2, ptr %j
  store i8 1, ptr %k
  %m0 = alloca i8
  store i8 2, ptr %m0
  %m1 = alloca i8
  store i8 0, ptr %m1
  br label %b0
b0:
  %t4 = load i8, ptr %j
  %t6 = load i32, ptr %i
  %t7 = zext i32 %t6 to i64
  %t8 = add i64 %t7, 3
  %t9 = trunc i64 %t8 to i32
  store i32 %t9, ptr %i
  %t10 = load i8, ptr %m1
  %t11 = zext i8 %t10 to i32
  %t5 = icmp eq i32 %t11, %t9
  br i1 %t5, label %b1, label %b1
b1:
  %t12 = load i8, ptr %j
  %t13 = add i8 %t12, 1
  store i8 %t13, ptr %j
  call void @use()
  ret void
b2:
  call void @use()
  %t14 = load i8, ptr %k
  %t15 = add i8 %t14, -1
  store i8 %t15, ptr %k
  %t17 = load i32, ptr %i
  %t16 = icmp slt i32 %t17, 3
  br i1 %t16, label %b3, label %b3
b3:
  store i8 1, ptr %j
  ret void
}
define void @f183(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i16 256, ptr %i
  store i64 255, ptr %j
  %m0 = alloca i16
  store i16 1, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  %t5 = load i16, ptr %i
  %t6 = add i16 %t5, 1
  store i16 %t6, ptr %i
  %t7 = load i16, ptr %i
  %t8 = icmp ne i32 %a, 256
  br i1 %t8, label %b3, label %b4
b1:
  call void @use()
  %t17 = load i16, ptr %s1, align 1
  %t18 = trunc i16 %t17 to i8
  %t19 = sext i8 %t18 to i32
  %t20 = trunc i32 %t19 to i16
  %t16 = icmp ugt i16 %t20, 0
  br i1 %t16, label %b5, label %b1
b2:
  call void @use()
  call void @use()
  br label %b3
b3:
  %t9 = load i16, ptr %i
  %t11 = load i64, ptr %j
  %t12 = load i16, ptr %m0
  %t13 = sext i16 %t12 to i64
  %t10 = icmp eq i64 %t11, %t13
  br i1 %t10, label %b3, label %b2
b4:
  %t14 = load i64, ptr %j
  %t15 = add i64 %t14, 256
  store i64 %t15, ptr %j
  store i64 0, ptr %j
  br label %b5
b5:
  ret void
}
define void @f184(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 255
  store i32 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 256
  store i32 %t4, ptr %s2
  store i32 2, ptr %i
  %m0 = alloca i64
  store i64 257, ptr %m0
  br label %b0
b0:
  %t5 = load i32, ptr %i
  %t6 = add i32 %t5, 256
  store i32 %t6, ptr %i
  %t8 = load i32, ptr %i
  %t9 = trunc i32 %t8 to i8
  %t7 = icmp sge i8 %t9, 0
  br i1 %t7, label %b5, label %b5
b1:
  call void @use()
  %t11 = load i32, ptr %i
  %t12 = trunc i32 %t11 to i16
  %t13 = load i64, ptr %m0
  %t14 = trunc i64 %t13 to i16
  %t10 = icmp ult i16 %t14, %t12
  br i1 %t10, label %b2, label %b2
b2:
  call void @use()
  %t16 = zext i32 %b to i64
  %t17 = trunc i64 %t16 to i8
  %t15 = icmp sgt i8 %t17, 0
  br i1 %t15, label %b5, label %b1
b3:
  call void @use()
  %t18 = icmp slt i32 %a, 127
  br i1 %t18, label %b4, label %b4
b4:
  %t20 = load i32, ptr %i
  %t21 = trunc i32 %t20 to i16
  %t19 = icmp eq i16 %t21, 3
  br i1 %t19, label %b5, label %b1
b5:
  call void @use()
  ret void
}
define void @f185(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 127
  store i32 %t3, ptr %s1
  store i8 1, ptr %i
  store i8 2, ptr %j
  %m0 = alloca i16
  store i16 257, ptr %m0
  br label %b0
b0:
  %t5 = load i32, ptr %s1, align 1
  %t4 = icmp sge i32 %t5, 0
  br i1 %t4, label %b1, label %b2
b1:
  %t6 = load i8, ptr %j
  %t7 = zext i8 %t6 to i32
  %t8 = add i32 %t7, 3
  %t9 = trunc i32 %t8 to i8
  store i8 %t9, ptr %j
  %t11 = load i8, ptr %j
  %t10 = icmp sle i8 -1, %t11
  br i1 %t10, label %b2, label %b1
b2:
  store i8 0, ptr %i
  %t12 = load i8, ptr %i
  %t13 = sext i8 %t12 to i32
  %t14 = add i32 %t13, 256
  %t15 = trunc i32 %t14 to i8
  store i8 %t15, ptr %i
  ret void
}
define void @f186(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %a, 0
  store i32 %t5, ptr %s2
  store i16 255, ptr %i
  store i16 255, ptr %j
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t7 = load i16, ptr %i
  %t8 = trunc i16 %t7 to i8
  %t6 = icmp sgt i8 2, %t8
  br i1 %t6, label %b2, label %b3
b1:
  store i16 0, ptr %j
  br label %b3
b2:
  %t9 = load i16, ptr %j
  %t10 = load i16, ptr %i
  %t11 = zext i16 %t10 to i64
  %t12 = add i64 %t11, 2
  %t13 = trunc i64 %t12 to i16
  store i16 %t13, ptr %i
  %t15 = load i16, ptr %j
  %t16 = sext i16 %t15 to i64
  %t17 = add i64 %t16, 3
  %t18 = trunc i64 %t17 to i16
  store i16 %t18, ptr %j
  %t19 = trunc i64 %t17 to i16
  %t20 = zext i16 %t19 to i32
  %t14 = icmp sle i32 0, %t20
  br i1 %t14, label %b4, label %b4
b3:
  %t21 = load i16, ptr %i
  %t23 = load i32, ptr %s2, align 1
  %t24 = trunc i32 %t23 to i16
  %t25 = trunc i16 %t24 to i8
  %t22 = icmp ult i8 %t25, 0
  br i1 %t22, label %b3, label %b4
b4:
  ret void
}
define void @f187(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 1
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i32 127, ptr %i
  store i8 0, ptr %j
  store i64 -1, ptr %k
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  %t4 = load i64, ptr %k
  %t5 = add i64 %t4, 1
  store i64 %t5, ptr %k
  %t7 = load i64, ptr %k
  %t8 = trunc i64 %t7 to i32
  %t9 = trunc i32 %t8 to i8
  %t10 = zext i8 %t9 to i64
  %t6 = icmp ule i64 %t10, 2
  br i1 %t6, label %b6, label %b4
b1:
  store i64 0, ptr %k
  %t26 = load i8, ptr %j
  %t27 = load i32, ptr %m0
  %t28 = trunc i32 %t27 to i8
  %t25 = icmp ule i8 %t28, %t26
  br i1 %t25, label %b4, label %b2
b2:
  %t19 = load i32, ptr %a.addr, align 1
  %t20 = trunc i32 %t19 to i16
  %t21 = zext i16 %t20 to i64
  %t22 = trunc i64 %t21 to i32
  %t18 = icmp ugt i32 %t22, 255
  br i1 %t18, label %b5, label %b3
b3:
  br label %b3
b4:
  %t11 = load i32, ptr %i
  %t12 = trunc i32 %t11 to i8
  %t13 = add i8 %t12, 0
  %t14 = zext i8 %t13 to i32
  store i32 %t14, ptr %i
  br label %b2
b5:
  call void @use()
  %t24 = load i32, ptr %a.addr, align 1
  %t23 = icmp ugt i32 %t24, 255
  br i1 %t23, label %b6, label %b7
b6:
  store i64 2, ptr %k
  store i8 0, ptr %j
  %t16 = load i16, ptr %s1, align 1
  %t17 = trunc i16 %t16 to i8
  %t15 = icmp uge i8 %t17, 1
  br i1 %t15, label %b7, label %b7
b7:
  ret void
}
define internal void @g188(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 256
  store i32 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 0
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i32 0, ptr %i
  store i8 0, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i8
  store i8 3, ptr %m0
  %m1 = alloca i8
  store i8 2, ptr %m1
  br label %b0
b0:
  %t6 = load i8, ptr %k
  %t7 = load i8, ptr %j
  %t8 = add i8 %t7, 1
  store i8 %t8, ptr %j
  %t10 = call i32 @input()
  %t9 = icmp slt i32 %t10, 1
  br i1 %t9, label %b2, label %b3
b1:
  call void @use()
  br label %b1
b2:
  %t11 = load i32, ptr %i
  %t12 = trunc i32 %t11 to i8
  %t13 = add i8 %t12, 1
  %t14 = zext i8 %t13 to i32
  store i32 %t14, ptr %i
  %t16 = load i8, ptr %j
  %t17 = load i8, ptr %m1
  %t15 = icmp uge i8 %t16, %t17
  br i1 %t15, label %b1, label %b3
b3:
  call void @use()
  call void @use()
  ret void
}
define void @f188(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i8 1, ptr %i
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  %t3 = load i8, ptr %i
  %t4 = sext i8 %t3 to i64
  %t5 = add i64 %t4, 1
  %t6 = trunc i64 %t5 to i8
  store i8 %t6, ptr %i
  %t8 = load i8, ptr %i
  %t7 = icmp ugt i8 %t8, 1
  br i1 %t7, label %b1, label %b2
b1:
  %t10 = load i8, ptr %s0, align 1
  %t11 = zext i8 %t10 to i32
  %t9 = icmp eq i32 %t11, 0
  br i1 %t9, label %b2, label %b2
b2:
  call void @g188(i32 2, i32 %b)
  call void @use()
  ret void
}
define internal void @g189(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 2, ptr %i
  store i32 127, ptr %j
  %m0 = alloca i8
  store i8 0, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  call void @use()
  store i32 0, ptr %j
  %t4 = load i32, ptr %i
  %t5 = trunc i32 %t4 to i16
  %t6 = zext i16 %t5 to i32
  %t3 = icmp ule i32 %t6, 0
  br i1 %t3, label %b3, label %b4
b1:
  %t17 = load i32, ptr %j
  %t18 = trunc i32 %t17 to i8
  %t19 = sext i8 %t18 to i64
  %t20 = load i32, ptr %m1
  %t21 = sext i32 %t20 to i64
  %t16 = icmp sge i64 %t19, %t21
  br i1 %t16, label %b4, label %b4
b2:
  %t22 = icmp sle i32 %a, 127
  br i1 %t22, label %b3, label %b3
b3:
  %t8 = load i32, ptr %i
  %t9 = trunc i32 %t8 to i8
  %t7 = icmp ult i8 %t9, 3
  br i1 %t7, label %b4, label %b4
b4:
  %t10 = load i32, ptr %i
  %t11 = load i32, ptr %j
  %t12 = load i32, ptr %i
  %t13 = trunc i32 %t12 to i8
  %t14 = add i8 %t13, -1
  %t15 = zext i8 %t14 to i32
  store i32 %t15, ptr %i
  ret void
}
define void @f189(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 256, ptr %i
  store i8 0, ptr %j
  store i64 256, ptr %k
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  call void @use()
  %t4 = call i32 @input()
  %t3 = icmp slt i32 %t4, 2
  br i1 %t3, label %b2, label %b4
b1:
  call void @use()
  %t20 = load i64, ptr %k
  %t21 = load i8, ptr %j
  %t22 = zext i8 %t21 to i64
  %t23 = add i64 %t22, 255
  %t24 = trunc i64 %t23 to i8
  store i8 %t24, ptr %j
  br label %b4
b2:
  store i64 2, ptr %k
  %t5 = load i64, ptr %k
  %t6 = add i64 %t5, 1
  store i64 %t6, ptr %k
  call void @use()
  %t8 = load i64, ptr %k
  %t9 = trunc i64 %t8 to i16
  %t10 = zext i16 %t9 to i64
  %t11 = trunc i64 %t10 to i32
  %t12 = load i64, ptr %m0
  %t13 = trunc i64 %t12 to i32
  %t7 = icmp ne i32 %t11, %t13
  br i1 %t7, label %b4, label %b3
b3:
  %t16 = load i32, ptr %i
  %t17 = zext i32 %t16 to i64
  %t18 = add i64 %t17, 1
  %t19 = trunc i64 %t18 to i32
  store i32 %t19, ptr %i
  br label %b3
b4:
  %t14 = load i8, ptr %j
  %t15 = add i8 %t14, -1
  store i8 %t15, ptr %j
  call void @g189(i32 2, i32 2)
  ret void
}
define internal void @g190(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 127
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %b, 256
  store i32 %t4, ptr %s2
  store i32 -1, ptr %i
  %m0 = alloca i16
  store i16 256, ptr %m0
  br label %b0
b0:
  %t6 = load i32, ptr %s0, align 1
  %t5 = icmp ugt i32 %t6, 1
  br i1 %t5, label %b3, label %b5
b1:
  call void @use()
  %t14 = load i32, ptr %i
  %t16 = load i32, ptr %s0, align 1
  %t15 = icmp ugt i32 %t16, 1
  br i1 %t15, label %b7, label %b5
b2:
  call void @use()
  %t22 = load i32, ptr %i
  %t23 = trunc i32 %t22 to i8
  %t24 = sext i8 %t23 to i32
  %t25 = load i16, ptr %m0
  %t26 = zext i16 %t25 to i32
  %t21 = icmp slt i32 %t24, %t26
  br i1 %t21, label %b3, label %b4
b3:
  br label %b1
b4:
  call void @use()
  %t28 = call i32 @input()
  %t27 = icmp slt i32 %t28, 3
  br i1 %t27, label %b6, label %b6
b5:
  %t8 = load i32, ptr %i
  %t9 = trunc i32 %t8 to i16
  %t10 = zext i16 %t9 to i64
  %t11 = trunc i64 %t10 to i32
  %t7 = icmp ne i32 %t11, 257
  br i1 %t7, label %b7, label %b6
b6:
  %t18 = load i32, ptr %i
  %t19 = load i16, ptr %m0
  %t20 = zext i16 %t19 to i32
  %t17 = icmp ult i32 %t20, %t18
  br i1 %t17, label %b7, label %b2
b7:
  %t12 = load i32, ptr %i
  %t13 = add i32 %t12, 1
  store i32 %t13, ptr %i
  ret void
}
define void @f190(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %b, 255
  store i32 %t4, ptr %s2
  store i8 -1, ptr %i
  store i8 0, ptr %j
  store i64 256, ptr %k
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  call void @g190(i32 %a, i32 %a)
  call void @use()
  %t6 = load i8, ptr %j
  %t7 = zext i8 %t6 to i64
  %t5 = icmp sle i64 255, %t7
  br i1 %t5, label %b1, label %b2
b1:
  call void @g190(i32 0, i32 1)
  %t9 = load i64, ptr %k
  %t8 = icmp sgt i64 %t9, -1
  br i1 %t8, label %b1, label %b2
b2:
  call void @use()
  store i64 0, ptr %k
  br label %b3
b3:
  ret void
}
define internal void @g191(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i8 0, ptr %i
  store i32 255, ptr %j
  %m0 = alloca i32
  store i32 255, ptr %m0
  br label %b0
b0:
  %t3 = load i8, ptr %i
  %t4 = sext i8 %t3 to i64
  %t5 = add i64 %t4, 256
  %t6 = trunc i64 %t5 to i8
  store i8 %t6, ptr %i
  call void @use()
  %t8 = load i32, ptr %j
  %t9 = load i32, ptr %m0
  %t7 = icmp sge i32 %t8, %t9
  br i1 %t7, label %b2, label %b3
b1:
  call void @use()
  %t14 = load i8, ptr %i
  ret void
b2:
  %t10 = load i32, ptr %j
  %t11 = trunc i32 %t10 to i8
  %t12 = add i8 %t11, 3
  %t13 = zext i8 %t12 to i32
  store i32 %t13, ptr %j
  br label %b1
b3:
  ret void
}
define void @f191(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %b, 255
  store i32 %t1, ptr %s0
  store i16 255, ptr %i
  %m0 = alloca i16
  store i16 257, ptr %m0
  br label %b0
b0:
  %t2 = load i16, ptr %i
  %t3 = zext i16 %t2 to i32
  %t4 = add i32 %t3, 255
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %i
  %t7 = load i16, ptr %i
  %t8 = sext i16 %t7 to i64
  %t9 = trunc i64 %t8 to i32
  %t10 = sext i32 %t9 to i64
  %t6 = icmp ule i64 %t10, -1
  br i1 %t6, label %b4, label %b1
b1:
  call void @use()
  br label %b4
b2:
  call void @use()
  %t17 = load i16, ptr %i
  %t16 = icmp sge i16 %t17, 3
  br i1 %t16, label %b4, label %b3
b3:
  %t18 = load i16, ptr %i
  %t19 = load i16, ptr %i
  %t20 = add i16 %t19, 1
  store i16 %t20, ptr %i
  %t22 = load i16, ptr %i
  %t23 = load i16, ptr %m0
  %t21 = icmp ule i16 %t22, %t23
  br i1 %t21, label %b4, label %b4
b4:
  %t11 = load i16, ptr %i
  %t12 = load i16, ptr %i
  %t13 = sext i16 %t12 to i64
  %t14 = add i64 %t13, 255
  %t15 = trunc i64 %t14 to i16
  store i16 %t15, ptr %i
  ret void
}
define void @f192(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 1, ptr %i
  %m0 = alloca i16
  store i16 256, ptr %m0
  %m1 = alloca i16
  store i16 256, ptr %m1
  br label %b0
b0:
  %t3 = load i32, ptr %i
  %t4 = add i32 %t3, 1
  store i32 %t4, ptr %i
  store i32 0, ptr %i
  %t6 = load i32, ptr %i
  %t7 = load i16, ptr %m0
  %t8 = zext i16 %t7 to i32
  %t5 = icmp ugt i32 %t6, %t8
  br i1 %t5, label %b1, label %b5
b1:
  br label %b6
b2:
  %t15 = load i32, ptr %i
  %t16 = trunc i32 %t15 to i8
  %t17 = sext i8 %t16 to i16
  %t18 = load i16, ptr %m0
  %t14 = icmp slt i16 %t17, %t18
  br i1 %t14, label %b6, label %b3
b3:
  %t20 = load i32, ptr %i
  %t21 = sext i32 %t20 to i64
  %t22 = load i16, ptr %m1
  %t23 = zext i16 %t22 to i64
  %t19 = icmp eq i64 %t23, %t21
  br i1 %t19, label %b6, label %b5
b4:
  call void @use()
  br label %b5
b5:
  %t9 = load i32, ptr %i
  %t11 = load i32, ptr %i
  %t12 = load i16, ptr %m0
  %t13 = sext i16 %t12 to i32
  %t10 = icmp sge i32 %t11, %t13
  br i1 %t10, label %b6, label %b4
b6:
  call void @use()
  ret void
}
define void @f193(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i64 127, ptr %i
  store i64 0, ptr %j
  %m0 = alloca i32
  store i32 257, ptr %m0
  %m1 = alloca i32
  store i32 257, ptr %m1
  br label %b0
b0:
  %t5 = load i64, ptr %i
  call void @use()
  %t7 = load i16, ptr %s1, align 1
  %t6 = icmp ugt i16 %t7, 3
  br i1 %t6, label %b5, label %b2
b1:
  call void @use()
  call void @use()
  %t15 = load i64, ptr %i
  %t16 = trunc i64 %t15 to i8
  %t14 = icmp ule i8 0, %t16
  br i1 %t14, label %b2, label %b5
b2:
  call void @use()
  %t8 = load i64, ptr %j
  %t9 = add i64 %t8, 2
  store i64 %t9, ptr %j
  %t10 = load i64, ptr %j
  br label %b3
b3:
  %t18 = load i64, ptr %i
  %t19 = trunc i64 %t18 to i32
  %t20 = trunc i32 %t19 to i8
  %t21 = zext i8 %t20 to i64
  %t17 = icmp sge i64 %t21, 254
  br i1 %t17, label %b5, label %b6
b4:
  store i64 0, ptr %i
  %t23 = load i64, ptr %j
  %t24 = trunc i64 %t23 to i8
  %t25 = zext i8 %t24 to i64
  %t26 = trunc i64 %t25 to i16
  %t22 = icmp uge i16 %t26, 3
  br i1 %t22, label %b6, label %b2
b5:
  %t11 = load i64, ptr %j
  %t13 = load i64, ptr %i
  %t12 = icmp ule i64 %t13, 2
  br i1 %t12, label %b6, label %b1
b6:
  ret void
}
define internal void @g194(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 1
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 0
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i32 0, ptr %i
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i16
  store i16 2, ptr %m1
  br label %b0
b0:
  %t6 = load i32, ptr %i
  %t7 = add i32 %t6, 1
  store i32 %t7, ptr %i
  br label %b2
b1:
  call void @use()
  call void @use()
  br label %b1
b2:
  call void @use()
  ret void
}
define void @f194(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 127
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 0
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i32 2, ptr %i
  store i8 -1, ptr %j
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i16
  store i16 2, ptr %m1
  br label %b0
b0:
  store i32 1, ptr %i
  %t6 = load i8, ptr %j
  %t7 = add i8 %t6, 0
  store i8 %t7, ptr %j
  br label %b1
b1:
  %t9 = load i32, ptr %i
  %t10 = add i32 %t9, 1
  store i32 %t10, ptr %i
  %t11 = zext i32 %t10 to i64
  %t12 = trunc i64 %t11 to i16
  %t13 = sext i16 %t12 to i32
  %t8 = icmp uge i32 4, %t13
  br i1 %t8, label %b2, label %b5
b2:
  call void @use()
  %t15 = load i32, ptr %i
  %t16 = trunc i32 %t15 to i16
  %t14 = icmp ult i16 %t16, 3
  br i1 %t14, label %b5, label %b4
b3:
  call void @use()
  br label %b5
b4:
  store i32 2, ptr %i
  %t17 = load i8, ptr %j
  call void @use()
  %t19 = call i32 @input()
  %t18 = icmp slt i32 %t19, 1
  br i1 %t18, label %b4, label %b5
b5:
  call void @use()
  ret void
}
define internal void @g195(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i64 0, ptr %i
  %m0 = alloca i32
  store i32 255, ptr %m0
  %m1 = alloca i64
  store i64 2, ptr %m1
  br label %b0
b0:
  call void @use()
  %t3 = load i64, ptr %i
  %t5 = call i32 @input()
  %t4 = icmp slt i32 %t5, 2
  br i1 %t4, label %b2, label %b5
b1:
  %t11 = load i64, ptr %i
  %t12 = trunc i64 %t11 to i16
  %t10 = icmp ule i16 1, %t12
  br i1 %t10, label %b6, label %b3
b2:
  store i64 0, ptr %i
  %t7 = load i8, ptr %a.addr, align 1
  %t6 = icmp ugt i8 %t7, 3
  br i1 %t6, label %b6, label %b3
b3:
  store i64 2, ptr %i
  ret void
b4:
  %t14 = load i64, ptr %i
  %t15 = trunc i64 %t14 to i16
  %t16 = sext i16 %t15 to i64
  %t17 = trunc i64 %t16 to i16
  %t18 = load i64, ptr %m1
  %t19 = trunc i64 %t18 to i16
  %t13 = icmp ult i16 %t19, %t17
  br i1 %t13, label %b6, label %b5
b5:
  br label %b6
b6:
  %t8 = load i64, ptr %i
  %t9 = add i64 %t8, 256
  store i64 %t9, ptr %i
  call void @use()
  ret void
}
define void @f195(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i16 1, ptr %i
  store i16 255, ptr %j
  %m0 = alloca i64
  store i64 255, ptr %m0
  br label %b0
b0:
  call void @g195(i32 2, i32 %b)
  %t5 = load i16, ptr %i
  %t6 = add i16 %t5, 2
  store i16 %t6, ptr %i
  %t7 = load i16, ptr %j
  %t8 = add i16 %t7, 1
  store i16 %t8, ptr %j
  br label %b3
b1:
  call void @use()
  call void @use()
  call void @use()
  %t10 = call i32 @input()
  %t9 = icmp slt i32 %t10, 3
  br i1 %t9, label %b3, label %b2
b2:
  br label %b1
b3:
  ret void
}
define void @f196(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i64
  %k = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i8 -2, ptr %i
  store i64 256, ptr %j
  store i16 2, ptr %k
  %m0 = alloca i16
  store i16 2, ptr %m0
  br label %b0
b0:
  call void @use()
  br label %b7
b1:
  call void @use()
  %t6 = zext i32 %b to i64
  %t5 = icmp ult i64 %t6, 0
  br i1 %t5, label %b5, label %b3
b2:
  %t7 = load i8, ptr %i
  call void @use()
  br label %b3
b3:
  call void @use()
  %t9 = load i8, ptr %i
  %t10 = load i16, ptr %m0
  %t11 = trunc i16 %t10 to i8
  %t8 = icmp ugt i8 %t9, %t11
  br i1 %t8, label %b4, label %b7
b4:
  store i64 1, ptr %j
  %t13 = zext i32 %b to i64
  %t12 = icmp ult i64 %t13, 0
  br i1 %t12, label %b5, label %b3
b5:
  %t14 = load i8, ptr %i
  %t15 = zext i8 %t14 to i32
  %t16 = add i32 %t15, 256
  %t17 = trunc i32 %t16 to i8
  store i8 %t17, ptr %i
  %t19 = load i16, ptr %s0, align 1
  %t18 = icmp ugt i16 %t19, 128
  br i1 %t18, label %b7, label %b7
b6:
  %t21 = load i64, ptr %j
  %t20 = icmp sge i64 %t21, 256
  br i1 %t20, label %b7, label %b7
b7:
  call void @use()
  %t3 = load i64, ptr %j
  %t4 = add i64 %t3, 1
  store i64 %t4, ptr %j
  ret void
}
define void @f197(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i64 -1, ptr %i
  store i32 -1, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  %t5 = load i64, ptr %i
  %t6 = add i64 %t5, 1
  store i64 %t6, ptr %i
  %t7 = load i64, ptr %i
  br label %b3
b1:
  ret void
b2:
  %t17 = load i32, ptr %j
  %t19 = load i32, ptr %j
  %t20 = trunc i32 %t19 to i8
  %t21 = sext i8 %t20 to i16
  %t22 = sext i16 %t21 to i64
  %t23 = load i64, ptr %m0
  %t18 = icmp sle i64 %t22, %t23
  br i1 %t18, label %b7, label %b6
b3:
  call void @use()
  store i64 1, ptr %i
  call void @use()
  %t9 = load i16, ptr %s1, align 1
  %t8 = icmp ugt i16 %t9, 0
  br i1 %t8, label %b5, label %b6
b4:
  call void @use()
  %t25 = load i32, ptr %a.addr, align 1
  %t24 = icmp ult i32 %t25, 1
  br i1 %t24, label %b2, label %b5
b5:
  %t11 = load i64, ptr %i
  %t12 = trunc i64 %t11 to i32
  %t13 = load i16, ptr %m1
  %t14 = sext i16 %t13 to i32
  %t10 = icmp sge i32 %t14, %t12
  br i1 %t10, label %b6, label %b3
b6:
  %t15 = load i32, ptr %j
  %t16 = add i32 %t15, 1
  store i32 %t16, ptr %j
  br label %b7
b7:
  store i32 0, ptr %j
  ret void
}
define internal void @g198(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %k = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i32 0, ptr %i
  store i16 -1, ptr %j
  store i16 255, ptr %k
  %m0 = alloca i64
  store i64 3, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  call void @use()
  %t6 = load i32, ptr %i
  %t7 = add i32 %t6, 2
  store i32 %t7, ptr %i
  %t8 = sext i32 %t7 to i64
  %t5 = icmp ule i64 %t8, 0
  br i1 %t5, label %b2, label %b3
b1:
  call void @use()
  call void @use()
  %t23 = load i32, ptr %i
  %t24 = sext i32 %t23 to i64
  %t22 = icmp sgt i64 -1, %t24
  br i1 %t22, label %b3, label %b2
b2:
  call void @use()
  store i32 0, ptr %i
  %t9 = load i16, ptr %j
  %t10 = trunc i16 %t9 to i8
  %t11 = add i8 %t10, 2
  %t12 = zext i8 %t11 to i16
  store i16 %t12, ptr %j
  %t14 = load i16, ptr %k
  %t15 = zext i16 %t14 to i32
  %t16 = add i32 %t15, 2
  %t17 = trunc i32 %t16 to i16
  store i16 %t17, ptr %k
  %t18 = trunc i32 %t16 to i16
  %t19 = zext i16 %t18 to i64
  %t20 = trunc i64 %t19 to i16
  %t13 = icmp uge i16 %t20, 256
  br i1 %t13, label %b3, label %b3
b3:
  %t21 = load i32, ptr %i
  call void @use()
  ret void
}
define void @f198(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 255
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i16 1, ptr %i
  store i64 -1, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  store i64 2, ptr %j
  %t5 = load i8, ptr %s0, align 1
  %t4 = icmp sle i8 %t5, 0
  br i1 %t4, label %b2, label %b2
b1:
  %t10 = load i64, ptr %j
  %t11 = trunc i64 %t10 to i8
  %t12 = add i8 %t11, 1
  %t13 = zext i8 %t12 to i64
  store i64 %t13, ptr %j
  %t14 = load i16, ptr %i
  %t15 = trunc i16 %t14 to i8
  %t16 = add i8 %t15, 1
  %t17 = sext i8 %t16 to i16
  store i16 %t17, ptr %i
  br label %b3
b2:
  store i16 0, ptr %i
  call void @use()
  call void @g198(i32 256, i32 2)
  %t7 = load i32, ptr %s0, align 1
  %t8 = sext i32 %t7 to i64
  %t9 = trunc i64 %t8 to i32
  %t6 = icmp ne i32 %t9, 127
  br i1 %t6, label %b3, label %b3
b3:
  call void @use()
  ret void
}
define internal void @g199(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  store i64 0, ptr %i
  %m0 = alloca i32
  store i32 255, ptr %m0
  br label %b0
b0:
  store i64 1, ptr %i
  br label %b1
b1:
  store i64 2, ptr %i
  %t3 = load i64, ptr %i
  %t4 = add i64 %t3, 1
  store i64 %t4, ptr %i
  %t2 = icmp ule i64 %t4, 0
  br i1 %t2, label %b2, label %b3
b2:
  call void @use()
  br label %b1
b3:
  call void @use()
  call void @use()
  call void @use()
  %t6 = load i64, ptr %i
  %t7 = trunc i64 %t6 to i8
  %t5 = icmp sge i8 %t7, 3
  br i1 %t5, label %b5, label %b4
b4:
  store i64 2, ptr %i
  %t9 = load i64, ptr %i
  %t10 = load i32, ptr %m0
  %t11 = zext i32 %t10 to i64
  %t8 = icmp sge i64 %t9, %t11
  br i1 %t8, label %b3, label %b1
b5:
  %t12 = load i64, ptr %i
  ret void
}
define void @f199(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i8 -2, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  %t3 = load i8, ptr %i
  %t4 = add i8 %t3, 1
  store i8 %t4, ptr %i
  %t5 = load i8, ptr %i
  br label %b1
b1:
  call void @use()
  call void @g199(i32 2, i32 1)
  br label %b3
b2:
  %t10 = load i8, ptr %i
  %t11 = sext i8 %t10 to i32
  %t12 = load i8, ptr %m0
  %t13 = zext i8 %t12 to i32
  %t9 = icmp ne i32 %t11, %t13
  br i1 %t9, label %b5, label %b4
b3:
  call void @use()
  %t6 = icmp ugt i32 %b, 255
  br i1 %t6, label %b4, label %b7
b4:
  %t8 = load i8, ptr %i
  %t7 = icmp ult i8 %t8, 1
  br i1 %t7, label %b1, label %b7
b5:
  call void @use()
  store i8 0, ptr %i
  br label %b4
b6:
  %t15 = call i32 @input()
  %t14 = icmp slt i32 %t15, 3
  br i1 %t14, label %b7, label %b7
b7:
  call void @use()
  ret void
}
define void @f200(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 1, ptr %i
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  %t3 = load i32, ptr %i
  %t4 = add i32 %t3, 1
  store i32 %t4, ptr %i
  call void @use()
  %t6 = load i32, ptr %a.addr, align 1
  %t5 = icmp sle i32 %t6, 128
  br i1 %t5, label %b4, label %b3
b1:
  call void @use()
  %t12 = load i32, ptr %i
  %t13 = trunc i32 %t12 to i8
  %t14 = add i8 %t13, 2
  %t15 = sext i8 %t14 to i32
  store i32 %t15, ptr %i
  %t17 = load i32, ptr %i
  %t18 = trunc i32 %t17 to i16
  %t19 = load i8, ptr %m0
  %t20 = zext i8 %t19 to i16
  %t16 = icmp ult i16 %t18, %t20
  br i1 %t16, label %b3, label %b7
b2:
  call void @use()
  %t8 = load i32, ptr %i
  %t9 = trunc i32 %t8 to i8
  %t10 = sext i8 %t9 to i64
  %t11 = trunc i64 %t10 to i16
  %t7 = icmp ult i16 %t11, 0
  br i1 %t7, label %b5, label %b1
b3:
  br label %b2
b4:
  call void @use()
  br label %b3
b5:
  call void @use()
  %t22 = load i16, ptr %s0, align 1
  %t23 = trunc i16 %t22 to i8
  %t21 = icmp slt i8 %t23, 127
  br i1 %t21, label %b7, label %b5
b6:
  call void @use()
  br label %b3
b7:
  call void @use()
  %t24 = load i32, ptr %i
  ret void
}
define void @f201(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i32
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 127
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 255
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i16 127, ptr %i
  store i32 -1, ptr %j
  store i32 127, ptr %k
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i64
  store i64 257, ptr %m1
  br label %b0
b0:
  call void @use()
  %t6 = load i32, ptr %k
  %t8 = trunc i32 %b to i16
  %t7 = icmp sle i16 %t8, 2
  br i1 %t7, label %b2, label %b1
b1:
  %t9 = load i32, ptr %j
  %t10 = trunc i32 %t9 to i8
  %t11 = add i8 %t10, 0
  %t12 = zext i8 %t11 to i32
  store i32 %t12, ptr %j
  store i32 1, ptr %j
  call void @use()
  br label %b4
b2:
  %t14 = load i16, ptr %i
  %t13 = icmp ult i16 %t14, 0
  br i1 %t13, label %b4, label %b2
b3:
  br label %b1
b4:
  ret void
}
define void @f202(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  store i8 127, ptr %i
  store i8 -1, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  %t3 = call i32 @input()
  %t2 = icmp slt i32 %t3, 2
  br i1 %t2, label %b2, label %b2
b1:
  %t7 = load i8, ptr %i
  %t8 = sext i8 %t7 to i32
  %t9 = add i32 %t8, 255
  %t10 = trunc i32 %t9 to i8
  store i8 %t10, ptr %i
  %t12 = load i32, ptr %a.addr, align 1
  %t11 = icmp sle i32 %t12, 128
  br i1 %t11, label %b1, label %b2
b2:
  %t4 = load i8, ptr %j
  %t5 = add i8 %t4, 1
  store i8 %t5, ptr %j
  call void @use()
  %t6 = load i8, ptr %j
  ret void
}
define void @f203(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i8 -1, ptr %i
  store i64 255, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i16
  store i16 255, ptr %m1
  br label %b0
b0:
  call void @use()
  %t3 = load i8, ptr %i
  %t4 = add i8 %t3, 3
  store i8 %t4, ptr %i
  %t5 = load i64, ptr %j
  br label %b5
b1:
  %t7 = load i8, ptr %s0, align 1
  %t8 = sext i8 %t7 to i64
  %t9 = trunc i64 %t8 to i8
  %t10 = sext i8 %t9 to i16
  %t6 = icmp ule i16 %t10, 0
  br i1 %t6, label %b5, label %b4
b2:
  store i64 0, ptr %j
  call void @use()
  br label %b2
b3:
  %t11 = load i64, ptr %j
  %t12 = add i64 %t11, 255
  store i64 %t12, ptr %j
  br label %b4
b4:
  call void @use()
  store i64 1, ptr %j
  call void @use()
  %t14 = load i8, ptr %i
  %t13 = icmp sge i8 %t14, 1
  br i1 %t13, label %b3, label %b3
b5:
  call void @use()
  ret void
}
define internal void @g204(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 256
  store i32 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 255
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i16 0, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  %t6 = load i16, ptr %i
  %t7 = zext i16 %t6 to i64
  %t8 = add i64 %t7, 255
  %t9 = trunc i64 %t8 to i16
  store i16 %t9, ptr %i
  %t10 = icmp ult i32 %b, 0
  br i1 %t10, label %b3, label %b3
b1:
  %t12 = icmp ult i32 %b, 0
  br i1 %t12, label %b6, label %b6
b2:
  call void @use()
  %t11 = icmp ult i32 %b, 0
  br i1 %t11, label %b5, label %b1
b3:
  br label %b2
b4:
  %t13 = load i16, ptr %i
  call void @use()
  call void @use()
  %t14 = icmp slt i32 %a, 3
  br i1 %t14, label %b5, label %b5
b5:
  br label %b2
b6:
  call void @use()
  ret void
}
define void @f204(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  store i64 255, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  %t2 = load i64, ptr %i
  %t3 = add i64 %t2, 2
  store i64 %t3, ptr %i
  store i64 1, ptr %i
  %t5 = load i32, ptr %s0, align 1
  %t4 = icmp ult i32 %t5, 2
  br i1 %t4, label %b1, label %b1
b1:
  store i64 1, ptr %i
  %t7 = load i64, ptr %i
  %t8 = trunc i64 %t7 to i32
  %t6 = icmp sge i32 %t8, -1
  br i1 %t6, label %b2, label %b2
b2:
  ret void
}
define internal void @g205(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i8 0, ptr %i
  %m0 = alloca i32
  store i32 255, ptr %m0
  br label %b0
b0:
  %t5 = load i8, ptr %i
  %t6 = add i8 %t5, 1
  store i8 %t6, ptr %i
  %t7 = load i8, ptr %i
  %t8 = add i8 %t7, 1
  store i8 %t8, ptr %i
  %t10 = load i8, ptr %i
  %t9 = icmp ule i8 0, %t10
  br i1 %t9, label %b1, label %b5
b1:
  call void @use()
  %t12 = load i32, ptr %a.addr, align 1
  %t13 = trunc i32 %t12 to i16
  %t11 = icmp uge i16 %t13, 0
  br i1 %t11, label %b4, label %b3
b2:
  call void @use()
  %t21 = load i32, ptr %a.addr, align 1
  %t22 = trunc i32 %t21 to i16
  %t20 = icmp uge i16 %t22, 0
  br i1 %t20, label %b5, label %b4
b3:
  call void @use()
  %t15 = load i8, ptr %i
  %t16 = zext i8 %t15 to i16
  %t14 = icmp sle i16 2, %t16
  br i1 %t14, label %b4, label %b4
b4:
  store i8 0, ptr %i
  %t18 = load i32, ptr %a.addr, align 1
  %t19 = trunc i32 %t18 to i16
  %t17 = icmp uge i16 %t19, 0
  br i1 %t17, label %b5, label %b5
b5:
  ret void
}
define void @f205(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  store i32 255, ptr %i
  store i32 -1, ptr %j
  store i32 256, ptr %k
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  call void @use()
  %t2 = load i32, ptr %i
  %t3 = trunc i32 %t2 to i8
  %t4 = add i8 %t3, 1
  %t5 = zext i8 %t4 to i32
  store i32 %t5, ptr %i
  store i32 2, ptr %i
  br label %b5
b1:
  store i32 0, ptr %j
  call void @g205(i32 %b, i32 2)
  %t7 = load i32, ptr %k
  %t8 = load i8, ptr %m0
  %t9 = zext i8 %t8 to i32
  %t6 = icmp ugt i32 %t7, %t9
  br i1 %t6, label %b3, label %b4
b2:
  %t10 = load i32, ptr %k
  %t11 = load i32, ptr %k
  %t12 = trunc i32 %t11 to i8
  %t13 = add i8 %t12, 1
  %t14 = zext i8 %t13 to i32
  store i32 %t14, ptr %k
  %t16 = load i32, ptr %i
  %t17 = trunc i32 %t16 to i8
  %t18 = load i8, ptr %m0
  %t15 = icmp sgt i8 %t17, %t18
  br i1 %t15, label %b4, label %b3
b3:
  %t20 = load i32, ptr %j
  %t21 = add i32 %t20, 1
  store i32 %t21, ptr %j
  %t19 = icmp slt i32 %t21, 2
  br i1 %t19, label %b4, label %b2
b4:
  call void @g205(i32 %a, i32 3)
  call void @use()
  %t23 = load i32, ptr %j
  %t22 = icmp sge i32 1, %t23
  br i1 %t22, label %b3, label %b2
b5:
  ret void
}
define void @f206(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i64 127, ptr %i
  %m0 = alloca i16
  store i16 256, ptr %m0
  br label %b0
b0:
  br label %b2
b1:
  call void @use()
  %t13 = load i64, ptr %i
  %t15 = load i64, ptr %i
  %t16 = trunc i64 %t15 to i32
  %t17 = trunc i32 %t16 to i8
  %t18 = load i16, ptr %m0
  %t19 = trunc i16 %t18 to i8
  %t14 = icmp ule i8 %t19, %t17
  br i1 %t14, label %b3, label %b4
b2:
  store i64 2, ptr %i
  %t6 = load i64, ptr %i
  %t7 = add i64 %t6, 1
  store i64 %t7, ptr %i
  %t8 = trunc i64 %t7 to i16
  %t5 = icmp ult i16 %t8, 254
  br i1 %t5, label %b3, label %b4
b3:
  call void @use()
  call void @use()
  %t10 = load i8, ptr %s1, align 1
  %t11 = zext i8 %t10 to i32
  %t9 = icmp ult i32 %t11, 255
  br i1 %t9, label %b2, label %b4
b4:
  %t12 = load i64, ptr %i
  ret void
}
define void @f207(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 255
  store i32 %t1, ptr %s0
  store i64 0, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i64
  store i64 255, ptr %m1
  br label %b0
b0:
  store i64 0, ptr %i
  %t2 = load i8, ptr %j
  %t3 = add i8 %t2, -1
  store i8 %t3, ptr %j
  br label %b4
b1:
  %t6 = load i64, ptr %i
  br label %b1
b2:
  call void @use()
  %t7 = load i64, ptr %i
  %t8 = trunc i64 %t7 to i8
  %t9 = add i8 %t8, 0
  %t10 = zext i8 %t9 to i64
  store i64 %t10, ptr %i
  %t12 = call i32 @input()
  %t11 = icmp slt i32 %t12, 1
  br i1 %t11, label %b4, label %b4
b3:
  call void @use()
  call void @use()
  %t14 = load i64, ptr %i
  %t13 = icmp uge i64 %t14, 4
  br i1 %t13, label %b6, label %b5
b4:
  %t4 = load i64, ptr %i
  br label %b7
b5:
  call void @use()
  call void @use()
  call void @use()
  %t16 = load i64, ptr %i
  %t17 = trunc i64 %t16 to i32
  %t18 = load i64, ptr %m1
  %t19 = trunc i64 %t18 to i32
  %t15 = icmp ne i32 %t17, %t19
  br i1 %t15, label %b6, label %b7
b6:
  store i8 2, ptr %j
  %t21 = trunc i32 %b to i16
  %t22 = sext i16 %t21 to i64
  %t23 = trunc i64 %t22 to i16
  %t20 = icmp uge i16 %t23, 0
  br i1 %t20, label %b7, label %b7
b7:
  call void @use()
  %t5 = load i64, ptr %i
  ret void
}
define void @f208(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 -1, ptr %i
  %m0 = alloca i16
  store i16 2, ptr %m0
  br label %b0
b0:
  %t4 = load i32, ptr %i
  %t5 = zext i32 %t4 to i64
  %t6 = load i16, ptr %m0
  %t7 = zext i16 %t6 to i64
  %t3 = icmp uge i64 %t7, %t5
  br i1 %t3, label %b1, label %b7
b1:
  %t8 = load i32, ptr %i
  %t9 = zext i32 %t8 to i64
  %t10 = add i64 %t9, 1
  %t11 = trunc i64 %t10 to i32
  store i32 %t11, ptr %i
  call void @use()
  br label %b1
b2:
  %t13 = load i32, ptr %i
  %t14 = trunc i32 %t13 to i8
  %t15 = load i16, ptr %m0
  %t16 = trunc i16 %t15 to i8
  %t12 = icmp ult i8 %t14, %t16
  br i1 %t12, label %b4, label %b7
b3:
  ret void
b4:
  br label %b6
b5:
  call void @use()
  %t18 = load i8, ptr %s0, align 1
  %t17 = icmp uge i8 %t18, 2
  br i1 %t17, label %b7, label %b1
b6:
  call void @use()
  %t19 = icmp slt i32 %b, 128
  br i1 %t19, label %b5, label %b7
b7:
  ret void
}
define internal void @g209(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  store i64 2, ptr %i
  %m0 = alloca i64
  store i64 3, ptr %m0
  br label %b0
b0:
  call void @use()
  call void @use()
  %t3 = load i64, ptr %i
  %t4 = add i64 %t3, 3
  store i64 %t4, ptr %i
  %t5 = trunc i64 %t4 to i32
  %t6 = trunc i32 %t5 to i16
  %t7 = trunc i16 %t6 to i8
  %t8 = load i64, ptr %m0
  %t9 = trunc i64 %t8 to i8
  %t2 = icmp ule i8 %t7, %t9
  br i1 %t2, label %b1, label %b3
b1:
  %t11 = load i64, ptr %i
  %t12 = trunc i64 %t11 to i16
  %t10 = icmp slt i16 %t12, 256
  br i1 %t10, label %b3, label %b2
b2:
  store i64 1, ptr %i
  %t16 = load i16, ptr %s0, align 1
  %t17 = zext i16 %t16 to i64
  %t15 = icmp ule i64 %t17, 0
  br i1 %t15, label %b4, label %b4
b3:
  %t14 = call i32 @input()
  %t13 = icmp slt i32 %t14, 1
  br i1 %t13, label %b1, label %b4
b4:
  ret void
}
define void @f209(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 255
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  store i8 1, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  store i8 0, ptr %i
  %t5 = load i8, ptr %i
  %t6 = add i8 %t5, 1
  store i8 %t6, ptr %i
  %t7 = zext i8 %t6 to i32
  %t8 = trunc i32 %t7 to i16
  %t9 = load i16, ptr %m1
  %t4 = icmp sge i16 %t9, %t8
  br i1 %t4, label %b2, label %b2
b1:
  store i8 1, ptr %i
  %t11 = load i8, ptr %i
  %t12 = zext i8 %t11 to i64
  %t13 = load i8, ptr %m0
  %t14 = sext i8 %t13 to i64
  %t10 = icmp ult i64 %t14, %t12
  br i1 %t10, label %b1, label %b2
b2:
  call void @use()
  ret void
}
define internal void @g210(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %k = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %b, 1
  store i32 %t5, ptr %s2
  store i64 255, ptr %i
  store i32 0, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i8
  store i8 2, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  call void @use()
  store i8 0, ptr %k
  br label %b5
b1:
  call void @use()
  call void @use()
  %t11 = icmp sge i32 %a, 0
  br i1 %t11, label %b6, label %b5
b2:
  call void @use()
  %t13 = load i32, ptr %j
  %t14 = trunc i32 %t13 to i8
  %t15 = add i8 %t14, 3
  %t16 = sext i8 %t15 to i32
  store i32 %t16, ptr %j
  %t17 = zext i32 %t16 to i64
  %t18 = trunc i64 %t17 to i32
  %t19 = trunc i32 %t18 to i8
  %t12 = icmp sge i8 %t19, 0
  br i1 %t12, label %b5, label %b4
b3:
  %t20 = load i32, ptr %j
  %t21 = trunc i32 %t20 to i8
  %t22 = add i8 %t21, 1
  %t23 = zext i8 %t22 to i32
  store i32 %t23, ptr %j
  %t24 = load i32, ptr %j
  %t25 = zext i32 %t24 to i64
  %t26 = add i64 %t25, 1
  %t27 = trunc i64 %t26 to i32
  store i32 %t27, ptr %j
  %t29 = load i8, ptr %k
  %t28 = icmp ule i8 4, %t29
  br i1 %t28, label %b6, label %b4
b4:
  call void @use()
  call void @use()
  %t31 = load i64, ptr %i
  %t32 = add i64 %t31, 3
  store i64 %t32, ptr %i
  %t33 = trunc i64 %t32 to i16
  %t30 = icmp slt i16 %t33, 2
  br i1 %t30, label %b5, label %b2
b5:
  %t6 = load i64, ptr %i
  %t7 = icmp sge i32 %a, 0
  br i1 %t7, label %b6, label %b6
b6:
  store i32 1, ptr %j
  %t8 = load i8, ptr %k
  %t9 = add i8 %t8, 2
  store i8 %t9, ptr %k
  %t10 = icmp sge i32 %a, 127
  br i1 %t10, label %b7, label %b7
b7:
  ret void
}
define void @f210(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 0, ptr %i
  %m0 = alloca i16
  store i16 256, ptr %m0
  %m1 = alloca i16
  store i16 3, ptr %m1
  br label %b0
b0:
  %t3 = load i32, ptr %i
  %t4 = load i32, ptr %i
  %t5 = trunc i32 %t4 to i8
  %t6 = add i8 %t5, 2
  %t7 = zext i8 %t6 to i32
  store i32 %t7, ptr %i
  %t9 = load i32, ptr %i
  %t10 = sext i32 %t9 to i64
  %t8 = icmp ult i64 %t10, 255
  br i1 %t8, label %b2, label %b1
b1:
  call void @use()
  %t11 = icmp ne i32 %a, 0
  br i1 %t11, label %b2, label %b2
b2:
  ret void
}
define void @f211(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %a, 0
  store i32 %t2, ptr %s1
  %s2 = alloca i16
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s2
  store i8 127, ptr %i
  store i16 255, ptr %j
  %m0 = alloca i32
  store i32 257, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b1
b1:
  call void @use()
  %t6 = load i16, ptr %s2, align 1
  %t7 = zext i16 %t6 to i64
  %t5 = icmp sge i64 %t7, 128
  br i1 %t5, label %b4, label %b6
b2:
  %t20 = load i16, ptr %j
  %t21 = load i16, ptr %j
  %t22 = trunc i16 %t21 to i8
  %t23 = add i8 %t22, 0
  %t24 = zext i8 %t23 to i16
  store i16 %t24, ptr %j
  store i16 1, ptr %j
  br label %b6
b3:
  %t15 = load i8, ptr %i
  %t16 = add i8 %t15, -1
  store i8 %t16, ptr %i
  %t18 = load i32, ptr %s1, align 1
  %t19 = trunc i32 %t18 to i8
  %t17 = icmp ne i8 %t19, 1
  br i1 %t17, label %b5, label %b5
b4:
  call void @use()
  call void @use()
  %t9 = load i16, ptr %j
  %t10 = sext i16 %t9 to i32
  %t11 = add i32 %t10, 255
  %t12 = trunc i32 %t11 to i16
  store i16 %t12, ptr %j
  %t8 = icmp ugt i16 2, %t12
  br i1 %t8, label %b3, label %b5
b5:
  store i16 0, ptr %j
  call void @use()
  br label %b4
b6:
  %t13 = load i16, ptr %j
  %t14 = add i16 %t13, 1
  store i16 %t14, ptr %j
  ret void
}
define void @f212(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %a, 255
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i8 1, ptr %i
  %m0 = alloca i16
  store i16 1, ptr %m0
  br label %b0
b0:
  call void @use()
  call void @use()
  %t7 = load i8, ptr %i
  %t9 = load i8, ptr %i
  %t10 = zext i8 %t9 to i64
  %t11 = trunc i64 %t10 to i32
  %t12 = zext i32 %t11 to i64
  %t8 = icmp slt i64 %t12, 255
  br i1 %t8, label %b3, label %b1
b1:
  br label %b2
b2:
  br label %b1
b3:
  call void @use()
  %t13 = load i8, ptr %i
  %t14 = sext i8 %t13 to i64
  %t15 = add i64 %t14, 255
  %t16 = trunc i64 %t15 to i8
  store i8 %t16, ptr %i
  ret void
}
define internal void @g213(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 2, ptr %i
  store i8 2, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  %t3 = load i8, ptr %j
  %t4 = sext i8 %t3 to i64
  %t5 = add i64 %t4, 255
  %t6 = trunc i64 %t5 to i8
  store i8 %t6, ptr %j
  br label %b2
b1:
  call void @use()
  call void @use()
  %t9 = load i32, ptr %i
  %t10 = sext i32 %t9 to i64
  %t11 = add i64 %t10, 255
  %t12 = trunc i64 %t11 to i32
  store i32 %t12, ptr %i
  %t13 = load i8, ptr %m0
  %t14 = sext i8 %t13 to i64
  %t8 = icmp sle i64 %t11, %t14
  br i1 %t8, label %b3, label %b3
b2:
  br label %b4
b3:
  %t15 = load i32, ptr %i
  %t17 = load i8, ptr %j
  %t18 = zext i8 %t17 to i32
  %t19 = trunc i32 %t18 to i8
  %t16 = icmp sge i8 -2, %t19
  br i1 %t16, label %b3, label %b4
b4:
  %t7 = load i8, ptr %j
  call void @use()
  ret void
}
define void @f213(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  store i64 255, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  %t4 = load i64, ptr %i
  %t5 = trunc i64 %t4 to i32
  %t6 = add i32 %t5, 3
  %t7 = sext i32 %t6 to i64
  store i64 %t7, ptr %i
  call void @use()
  store i64 0, ptr %i
  %t9 = load i64, ptr %i
  %t8 = icmp slt i64 %t9, 1
  br i1 %t8, label %b2, label %b2
b1:
  %t11 = load i32, ptr %a.addr, align 1
  %t10 = icmp ne i32 %t11, 3
  br i1 %t10, label %b2, label %b2
b2:
  call void @use()
  ret void
}
define void @f214(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  store i32 0, ptr %i
  store i32 1, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i64
  store i64 257, ptr %m1
  br label %b0
b0:
  %t2 = load i8, ptr %k
  %t3 = zext i8 %t2 to i32
  %t4 = add i32 %t3, 3
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %k
  %t7 = load i32, ptr %a.addr, align 1
  %t8 = trunc i32 %t7 to i8
  %t9 = sext i8 %t8 to i32
  %t10 = trunc i32 %t9 to i16
  %t6 = icmp ule i16 %t10, 256
  br i1 %t6, label %b1, label %b3
b1:
  call void @use()
  %t11 = load i32, ptr %i
  %t12 = add i32 %t11, 1
  store i32 %t12, ptr %i
  ret void
b2:
  call void @use()
  ret void
b3:
  call void @use()
  call void @use()
  br label %b5
b4:
  call void @use()
  %t14 = call i32 @input()
  %t13 = icmp slt i32 %t14, 2
  br i1 %t13, label %b5, label %b4
b5:
  call void @use()
  ret void
}
define void @f215(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 127
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  store i8 2, ptr %i
  store i32 127, ptr %j
  store i32 254, ptr %k
  %m0 = alloca i32
  store i32 1, ptr %m0
  %m1 = alloca i16
  store i16 257, ptr %m1
  br label %b0
b0:
  call void @use()
  %t5 = load i32, ptr %s0, align 1
  %t6 = sext i32 %t5 to i64
  %t7 = trunc i64 %t6 to i8
  %t8 = zext i8 %t7 to i64
  %t4 = icmp uge i64 %t8, 0
  br i1 %t4, label %b2, label %b2
b1:
  %t10 = call i32 @input()
  %t9 = icmp slt i32 %t10, 1
  br i1 %t9, label %b2, label %b1
b2:
  ret void
}
define void @f216(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 255
  store i32 %t3, ptr %s1
  store i64 2, ptr %i
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  %t4 = load i64, ptr %i
  %t5 = add i64 %t4, 1
  store i64 %t5, ptr %i
  %t7 = load i64, ptr %i
  %t8 = trunc i64 %t7 to i8
  %t9 = sext i8 %t8 to i32
  %t10 = trunc i32 %t9 to i8
  %t11 = load i8, ptr %m0
  %t6 = icmp ugt i8 %t10, %t11
  br i1 %t6, label %b1, label %b3
b1:
  %t13 = zext i32 %b to i64
  %t12 = icmp sle i64 %t13, 255
  br i1 %t12, label %b3, label %b4
b2:
  %t20 = load i64, ptr %i
  %t22 = load i64, ptr %i
  %t23 = load i8, ptr %m0
  %t24 = sext i8 %t23 to i64
  %t21 = icmp ule i64 %t24, %t22
  br i1 %t21, label %b1, label %b4
b3:
  store i64 0, ptr %i
  call void @use()
  %t15 = zext i32 %b to i64
  %t14 = icmp sle i64 %t15, 255
  br i1 %t14, label %b4, label %b5
b4:
  %t16 = load i64, ptr %i
  %t17 = add i64 %t16, 256
  store i64 %t17, ptr %i
  call void @use()
  %t19 = load i16, ptr %s0, align 1
  %t18 = icmp eq i16 %t19, 1
  br i1 %t18, label %b2, label %b5
b5:
  br label %b7
b6:
  call void @use()
  br label %b4
b7:
  ret void
}
define void @f217(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i16 0, ptr %i
  store i16 1, ptr %j
  %m0 = alloca i64
  store i64 3, ptr %m0
  br label %b0
b0:
  %t3 = load i16, ptr %i
  %t4 = add i16 %t3, 3
  store i16 %t4, ptr %i
  br label %b1
b1:
  %t5 = load i16, ptr %j
  %t6 = trunc i16 %t5 to i8
  %t7 = add i8 %t6, 1
  %t8 = zext i8 %t7 to i16
  store i16 %t8, ptr %j
  br label %b3
b2:
  call void @use()
  call void @use()
  %t11 = trunc i32 %b to i16
  %t12 = zext i16 %t11 to i64
  %t10 = icmp eq i64 %t12, 128
  br i1 %t10, label %b3, label %b3
b3:
  %t9 = load i16, ptr %i
  ret void
}
define void @f218(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i32 0, ptr %i
  store i8 1, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  call void @use()
  store i8 0, ptr %j
  %t6 = sext i32 %a to i64
  %t5 = icmp ugt i64 %t6, 1
  br i1 %t5, label %b2, label %b2
b1:
  call void @use()
  %t8 = load i8, ptr %j
  %t9 = sext i8 %t8 to i64
  %t10 = trunc i64 %t9 to i32
  %t7 = icmp sgt i32 4, %t10
  br i1 %t7, label %b4, label %b2
b2:
  br label %b4
b3:
  %t11 = load i32, ptr %i
  %t12 = sext i32 %t11 to i64
  %t13 = add i64 %t12, 1
  %t14 = trunc i64 %t13 to i32
  store i32 %t14, ptr %i
  %t15 = load i8, ptr %j
  %t17 = load i32, ptr %i
  %t18 = trunc i32 %t17 to i16
  %t19 = load i8, ptr %m1
  %t20 = sext i8 %t19 to i16
  %t16 = icmp ule i16 %t18, %t20
  br i1 %t16, label %b4, label %b4
b4:
  ret void
}
define internal void @g219(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 -1, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  call void @use()
  br label %b4
b1:
  call void @use()
  br label %b2
b2:
  store i32 0, ptr %i
  call void @use()
  %t7 = icmp eq i32 %a, 256
  br i1 %t7, label %b1, label %b4
b3:
  call void @use()
  %t8 = load i32, ptr %i
  %t9 = add i32 %t8, 256
  store i32 %t9, ptr %i
  call void @use()
  %t11 = call i32 @input()
  %t10 = icmp slt i32 %t11, 3
  br i1 %t10, label %b4, label %b4
b4:
  %t3 = load i32, ptr %j
  %t4 = zext i32 %t3 to i64
  %t5 = add i64 %t4, 3
  %t6 = trunc i64 %t5 to i32
  store i32 %t6, ptr %j
  ret void
}
define void @f219(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 1
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  store i8 0, ptr %i
  %m0 = alloca i32
  store i32 255, ptr %m0
  br label %b0
b0:
  %t4 = load i8, ptr %i
  %t5 = load i8, ptr %i
  %t6 = zext i8 %t5 to i64
  %t7 = add i64 %t6, 1
  %t8 = trunc i64 %t7 to i8
  store i8 %t8, ptr %i
  %t10 = load i8, ptr %s1, align 1
  %t9 = icmp ne i8 %t10, -128
  br i1 %t9, label %b1, label %b2
b1:
  %t12 = load i8, ptr %i
  %t13 = load i32, ptr %m0
  %t14 = trunc i32 %t13 to i8
  %t11 = icmp eq i8 %t12, %t14
  br i1 %t11, label %b2, label %b2
b2:
  call void @use()
  %t16 = call i32 @input()
  %t15 = icmp slt i32 %t16, 2
  br i1 %t15, label %b1, label %b1
b3:
  call void @use()
  ret void
}
define internal void @g220(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i32 254, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  %t5 = load i32, ptr %i
  %t6 = load i32, ptr %i
  %t7 = load i32, ptr %i
  %t8 = add i32 %t7, 1
  store i32 %t8, ptr %i
  %t10 = load i32, ptr %i
  %t11 = trunc i32 %t10 to i16
  %t12 = zext i16 %t11 to i32
  %t9 = icmp sge i32 %t12, 3
  br i1 %t9, label %b1, label %b1
b1:
  %t13 = load i32, ptr %i
  %t14 = load i32, ptr %i
  %t16 = call i32 @input()
  %t15 = icmp slt i32 %t16, 1
  br i1 %t15, label %b1, label %b1
b2:
  store i32 0, ptr %i
  ret void
}
define void @f220(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %a, 127
  store i32 %t2, ptr %s1
  %s2 = alloca i8
  %t3 = add i32 %b, 256
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s2
  store i64 256, ptr %i
  %m0 = alloca i16
  store i16 1, ptr %m0
  br label %b0
b0:
  %t5 = load i64, ptr %i
  %t6 = trunc i64 %t5 to i8
  %t7 = add i8 %t6, 1
  %t8 = zext i8 %t7 to i64
  store i64 %t8, ptr %i
  %t10 = call i32 @input()
  %t9 = icmp slt i32 %t10, 2
  br i1 %t9, label %b1, label %b1
b1:
  call void @use()
  %t12 = load i64, ptr %i
  %t13 = trunc i64 %t12 to i8
  %t14 = zext i8 %t13 to i16
  %t15 = load i16, ptr %m0
  %t11 = icmp uge i16 %t14, %t15
  br i1 %t11, label %b2, label %b4
b2:
  store i64 0, ptr %i
  call void @use()
  br label %b4
b3:
  call void @use()
  call void @use()
  br label %b1
b4:
  store i64 2, ptr %i
  ret void
}
define internal void @g221(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i8 -2, ptr %i
  store i64 0, ptr %j
  %m0 = alloca i64
  store i64 1, ptr %m0
  br label %b0
b0:
  call void @use()
  call void @use()
  %t6 = load i64, ptr %j
  %t7 = trunc i64 %t6 to i8
  %t8 = sext i8 %t7 to i16
  %t5 = icmp sge i16 2, %t8
  br i1 %t5, label %b3, label %b2
b1:
  %t13 = load i64, ptr %j
  %t15 = load i8, ptr %i
  %t16 = sext i8 %t15 to i16
  %t17 = trunc i16 %t16 to i8
  %t18 = load i64, ptr %m0
  %t19 = trunc i64 %t18 to i8
  %t14 = icmp ugt i8 %t17, %t19
  br i1 %t14, label %b3, label %b2
b2:
  call void @use()
  %t9 = load i8, ptr %i
  %t10 = sext i8 %t9 to i64
  %t11 = add i64 %t10, 256
  %t12 = trunc i64 %t11 to i8
  store i8 %t12, ptr %i
  ret void
b3:
  call void @use()
  call void @use()
  ret void
}
define void @f221(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 127
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 0
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i64 255, ptr %i
  store i64 2, ptr %j
  %m0 = alloca i64
  store i64 1, ptr %m0
  br label %b0
b0:
  %t6 = load i64, ptr %i
  call void @use()
  %t8 = load i64, ptr %j
  %t9 = add i64 %t8, 2
  store i64 %t9, ptr %j
  %t10 = trunc i64 %t9 to i32
  %t11 = zext i32 %t10 to i64
  %t7 = icmp sge i64 %t11, 0
  br i1 %t7, label %b2, label %b6
b1:
  %t28 = load i64, ptr %j
  %t29 = load i64, ptr %i
  %t30 = add i64 %t29, 256
  store i64 %t30, ptr %i
  %t32 = call i32 @input()
  %t31 = icmp slt i32 %t32, 3
  br i1 %t31, label %b5, label %b7
b2:
  %t13 = load i64, ptr %j
  %t14 = trunc i64 %t13 to i32
  %t15 = load i64, ptr %m0
  %t16 = trunc i64 %t15 to i32
  %t12 = icmp ule i32 %t14, %t16
  br i1 %t12, label %b5, label %b6
b3:
  %t19 = load i64, ptr %i
  %t20 = trunc i64 %t19 to i8
  %t21 = add i8 %t20, 1
  %t22 = zext i8 %t21 to i64
  store i64 %t22, ptr %i
  %t23 = load i64, ptr %j
  ret void
b4:
  call void @use()
  %t34 = load i64, ptr %i
  %t33 = icmp slt i64 %t34, 255
  br i1 %t33, label %b1, label %b6
b5:
  %t25 = load i64, ptr %i
  %t26 = trunc i64 %t25 to i8
  %t27 = sext i8 %t26 to i64
  %t24 = icmp ugt i64 0, %t27
  br i1 %t24, label %b5, label %b7
b6:
  store i64 2, ptr %i
  %t17 = icmp sle i32 %b, 3
  br i1 %t17, label %b3, label %b7
b7:
  %t18 = load i64, ptr %i
  call void @use()
  ret void
}
define void @f222(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 127
  store i32 %t2, ptr %s1
  %s2 = alloca i16
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s2
  store i8 0, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i32
  store i32 256, ptr %m0
  br label %b0
b0:
  call void @use()
  store i8 2, ptr %i
  br label %b1
b1:
  call void @use()
  br label %b5
b2:
  %t7 = load i8, ptr %i
  %t8 = sext i8 %t7 to i32
  %t9 = add i32 %t8, 255
  %t10 = trunc i32 %t9 to i8
  store i8 %t10, ptr %i
  call void @use()
  %t12 = call i32 @input()
  %t11 = icmp slt i32 %t12, 1
  br i1 %t11, label %b6, label %b5
b3:
  %t13 = load i8, ptr %j
  %t14 = zext i8 %t13 to i32
  %t15 = add i32 %t14, 256
  %t16 = trunc i32 %t15 to i8
  store i8 %t16, ptr %j
  br label %b3
b4:
  br label %b1
b5:
  %t6 = zext i32 %a to i64
  %t5 = icmp sgt i64 %t6, 0
  br i1 %t5, label %b5, label %b6
b6:
  ret void
}
define internal void @g223(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 255
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 255
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i32 256, ptr %i
  store i32 -1, ptr %j
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  %t7 = load i32, ptr %i
  %t6 = icmp slt i32 %t7, 2
  br i1 %t6, label %b2, label %b2
b1:
  %t30 = load i32, ptr %j
  %t31 = trunc i32 %t30 to i8
  %t29 = icmp uge i8 %t31, 3
  br i1 %t29, label %b2, label %b6
b2:
  call void @use()
  %t9 = load i32, ptr %i
  %t8 = icmp ule i32 %t9, 254
  br i1 %t8, label %b4, label %b7
b3:
  %t33 = load i32, ptr %j
  %t34 = trunc i32 %t33 to i16
  %t35 = load i32, ptr %m0
  %t36 = trunc i32 %t35 to i16
  %t32 = icmp slt i16 %t34, %t36
  br i1 %t32, label %b5, label %b3
b4:
  %t10 = load i32, ptr %i
  %t11 = add i32 %t10, 2
  store i32 %t11, ptr %i
  store i32 2, ptr %j
  %t12 = load i32, ptr %j
  %t13 = trunc i32 %t12 to i8
  %t14 = add i8 %t13, 1
  %t15 = zext i8 %t14 to i32
  store i32 %t15, ptr %j
  %t17 = load i32, ptr %j
  %t16 = icmp uge i32 %t17, 2
  br i1 %t16, label %b6, label %b5
b5:
  %t19 = load i32, ptr %j
  %t20 = trunc i32 %t19 to i8
  %t21 = sext i8 %t20 to i32
  %t22 = zext i32 %t21 to i64
  %t23 = load i32, ptr %m0
  %t24 = sext i32 %t23 to i64
  %t18 = icmp sle i64 %t24, %t22
  br i1 %t18, label %b6, label %b4
b6:
  call void @use()
  %t26 = load i32, ptr %j
  %t27 = sext i32 %t26 to i64
  %t28 = trunc i64 %t27 to i8
  %t25 = icmp sge i8 %t28, 0
  br i1 %t25, label %b7, label %b7
b7:
  ret void
}
define void @f223(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i64 0, ptr %i
  %m0 = alloca i32
  store i32 256, ptr %m0
  br label %b0
b0:
  store i64 1, ptr %i
  %t3 = load i64, ptr %i
  call void @use()
  br label %b3
b1:
  %t4 = load i64, ptr %i
  %t5 = add i64 %t4, 1
  store i64 %t5, ptr %i
  call void @use()
  %t7 = load i16, ptr %s0, align 1
  %t6 = icmp ugt i16 %t7, 256
  br i1 %t6, label %b4, label %b6
b2:
  call void @g223(i32 %b, i32 2)
  %t9 = load i64, ptr %i
  %t10 = trunc i64 %t9 to i16
  %t11 = sext i16 %t10 to i64
  %t8 = icmp ule i64 -1, %t11
  br i1 %t8, label %b6, label %b5
b3:
  store i64 0, ptr %i
  call void @use()
  br label %b3
b4:
  call void @use()
  call void @use()
  call void @use()
  br label %b6
b5:
  %t12 = load i64, ptr %i
  %t13 = trunc i64 %t12 to i32
  %t14 = add i32 %t13, 2
  %t15 = sext i32 %t14 to i64
  store i64 %t15, ptr %i
  %t17 = load i16, ptr %s0, align 1
  %t16 = icmp sgt i16 %t17, 2
  br i1 %t16, label %b3, label %b6
b6:
  call void @use()
  ret void
}
define void @f224(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 255
  store i32 %t2, ptr %s1
  store i64 0, ptr %i
  store i8 -1, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i8
  store i8 0, ptr %m1
  br label %b0
b0:
  store i8 1, ptr %j
  call void @use()
  %t3 = load i64, ptr %i
  %t4 = add i64 %t3, 3
  store i64 %t4, ptr %i
  %t6 = load i8, ptr %s1, align 1
  %t7 = sext i8 %t6 to i64
  %t5 = icmp eq i64 %t7, 0
  br i1 %t5, label %b1, label %b1
b1:
  call void @use()
  %t9 = load i32, ptr %s1, align 1
  %t10 = zext i32 %t9 to i64
  %t8 = icmp eq i64 %t10, 0
  br i1 %t8, label %b1, label %b3
b2:
  call void @use()
  call void @use()
  br label %b1
b3:
  call void @use()
  %t11 = load i8, ptr %j
  %t12 = load i8, ptr %j
  %t13 = add i8 %t12, 3
  store i8 %t13, ptr %j
  ret void
}
define void @f225(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %a, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 127
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %b, 256
  store i32 %t4, ptr %s2
  store i64 256, ptr %i
  %m0 = alloca i16
  store i16 256, ptr %m0
  %m1 = alloca i8
  store i8 3, ptr %m1
  br label %b0
b0:
  call void @use()
  call void @use()
  %t5 = icmp ugt i32 %a, 3
  br i1 %t5, label %b5, label %b4
b1:
  call void @use()
  %t18 = load i16, ptr %s0, align 1
  %t17 = icmp ugt i16 %t18, 0
  br i1 %t17, label %b6, label %b1
b2:
  store i64 0, ptr %i
  %t20 = load i16, ptr %s1, align 1
  %t19 = icmp sgt i16 %t20, 127
  br i1 %t19, label %b6, label %b3
b3:
  call void @use()
  br label %b3
b4:
  store i64 1, ptr %i
  %t6 = load i64, ptr %i
  %t7 = load i64, ptr %i
  %t8 = trunc i64 %t7 to i32
  %t9 = add i32 %t8, 255
  %t10 = sext i32 %t9 to i64
  store i64 %t10, ptr %i
  %t12 = load i64, ptr %i
  %t13 = load i16, ptr %m0
  %t14 = sext i16 %t13 to i64
  %t11 = icmp ne i64 %t12, %t14
  br i1 %t11, label %b6, label %b5
b5:
  %t16 = trunc i32 %a to i8
  %t15 = icmp ugt i8 %t16, 3
  br i1 %t15, label %b6, label %b6
b6:
  call void @use()
  ret void
}
define internal void @g226(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i16 2, ptr %i
  store i8 0, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i16
  store i16 3, ptr %m0
  br label %b0
b0:
  call void @use()
  store i32 1, ptr %k
  %t4 = call i32 @input()
  %t3 = icmp slt i32 %t4, 3
  br i1 %t3, label %b4, label %b4
b1:
  store i32 0, ptr %k
  %t12 = load i16, ptr %s0, align 1
  %t13 = zext i16 %t12 to i64
  %t11 = icmp sgt i64 %t13, 128
  br i1 %t11, label %b5, label %b2
b2:
  %t14 = load i16, ptr %i
  %t15 = add i16 %t14, 1
  store i16 %t15, ptr %i
  call void @use()
  br label %b1
b3:
  %t16 = load i32, ptr %k
  %t17 = add i32 %t16, 255
  store i32 %t17, ptr %k
  call void @use()
  br label %b6
b4:
  store i16 0, ptr %i
  %t6 = load i8, ptr %j
  %t7 = load i16, ptr %m0
  %t8 = trunc i16 %t7 to i8
  %t5 = icmp sgt i8 %t6, %t8
  br i1 %t5, label %b6, label %b5
b5:
  call void @use()
  br label %b4
b6:
  %t9 = load i8, ptr %j
  %t10 = add i8 %t9, 1
  store i8 %t10, ptr %j
  call void @use()
  call void @use()
  ret void
}
define void @f226(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 0
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 256
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i32 254, ptr %i
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t7 = load i32, ptr %i
  %t8 = add i32 %t7, 2
  store i32 %t8, ptr %i
  %t9 = trunc i32 %t8 to i16
  %t10 = zext i16 %t9 to i64
  %t11 = load i8, ptr %m0
  %t12 = sext i8 %t11 to i64
  %t6 = icmp ule i64 %t12, %t10
  br i1 %t6, label %b6, label %b1
b1:
  br label %b2
b2:
  call void @g226(i32 2, i32 3)
  %t14 = load i32, ptr %i
  %t15 = trunc i32 %t14 to i16
  %t16 = zext i16 %t15 to i32
  %t17 = sext i32 %t16 to i64
  %t13 = icmp ne i64 3, %t17
  br i1 %t13, label %b1, label %b4
b3:
  %t21 = load i32, ptr %i
  %t23 = load i32, ptr %i
  %t24 = trunc i32 %t23 to i8
  %t25 = sext i8 %t24 to i16
  %t22 = icmp sge i16 %t25, 0
  br i1 %t22, label %b5, label %b5
b4:
  call void @use()
  call void @g226(i32 2, i32 0)
  call void @use()
  %t19 = call i32 @input()
  %t18 = icmp slt i32 %t19, 1
  br i1 %t18, label %b5, label %b6
b5:
  store i32 0, ptr %i
  %t20 = load i32, ptr %i
  br label %b4
b6:
  ret void
}
define internal void @g227(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 255
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 127
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i8 -1, ptr %i
  %m0 = alloca i16
  store i16 257, ptr %m0
  br label %b0
b0:
  call void @use()
  call void @use()
  call void @use()
  %t7 = load i8, ptr %i
  %t8 = zext i8 %t7 to i64
  %t9 = trunc i64 %t8 to i16
  %t10 = sext i16 %t9 to i64
  %t11 = load i16, ptr %m0
  %t12 = sext i16 %t11 to i64
  %t6 = icmp ugt i64 %t10, %t12
  br i1 %t6, label %b4, label %b2
b1:
  call void @use()
  %t26 = load i8, ptr %i
  %t27 = zext i8 %t26 to i64
  %t28 = trunc i64 %t27 to i8
  %t25 = icmp sle i8 3, %t28
  br i1 %t25, label %b5, label %b5
b2:
  %t13 = load i8, ptr %i
  %t14 = add i8 %t13, 0
  store i8 %t14, ptr %i
  %t16 = load i8, ptr %i
  %t17 = sext i8 %t16 to i16
  %t18 = zext i16 %t17 to i32
  %t19 = sext i32 %t18 to i64
  %t15 = icmp ule i64 %t19, 1
  br i1 %t15, label %b5, label %b5
b3:
  store i8 0, ptr %i
  %t30 = load i8, ptr %i
  %t29 = icmp ne i8 -1, %t30
  br i1 %t29, label %b5, label %b5
b4:
  call void @use()
  %t21 = load i8, ptr %i
  %t22 = zext i8 %t21 to i64
  %t23 = load i16, ptr %m0
  %t24 = sext i16 %t23 to i64
  %t20 = icmp eq i64 %t22, %t24
  br i1 %t20, label %b1, label %b5
b5:
  store i8 2, ptr %i
  ret void
}
define void @f227(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i64 0, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i64
  store i64 3, ptr %m0
  br label %b0
b0:
  %t5 = load i8, ptr %j
  %t6 = zext i8 %t5 to i64
  %t7 = add i64 %t6, 255
  %t8 = trunc i64 %t7 to i8
  store i8 %t8, ptr %j
  %t9 = load i64, ptr %i
  %t10 = add i64 %t9, 256
  store i64 %t10, ptr %i
  store i8 0, ptr %j
  %t12 = load i64, ptr %i
  %t13 = trunc i64 %t12 to i8
  %t14 = zext i8 %t13 to i32
  %t11 = icmp ne i32 3, %t14
  br i1 %t11, label %b2, label %b3
b1:
  br label %b5
b2:
  br label %b6
b3:
  store i64 0, ptr %i
  call void @use()
  br label %b1
b4:
  br label %b2
b5:
  call void @g227(i32 2, i32 0)
  br label %b7
b6:
  %t19 = load i8, ptr %j
  %t21 = load i32, ptr %a.addr, align 1
  %t22 = sext i32 %t21 to i64
  %t20 = icmp sge i64 %t22, 256
  br i1 %t20, label %b7, label %b6
b7:
  %t15 = load i64, ptr %i
  %t16 = trunc i64 %t15 to i32
  %t17 = add i32 %t16, 255
  %t18 = zext i32 %t17 to i64
  store i64 %t18, ptr %i
  ret void
}
define void @f228(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %k = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 256
  store i32 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 1
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i32 255, ptr %i
  store i16 256, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i64
  store i64 256, ptr %m1
  br label %b0
b0:
  %t6 = load i16, ptr %j
  %t7 = add i16 %t6, 1
  store i16 %t7, ptr %j
  call void @use()
  store i32 1, ptr %i
  %t9 = load i16, ptr %j
  %t8 = icmp ule i16 1, %t9
  br i1 %t8, label %b4, label %b1
b1:
  call void @use()
  %t11 = load i16, ptr %j
  %t12 = load i64, ptr %m1
  %t13 = trunc i64 %t12 to i16
  %t10 = icmp sgt i16 %t11, %t13
  br i1 %t10, label %b3, label %b1
b2:
  %t22 = load i16, ptr %j
  br label %b1
b3:
  br label %b4
b4:
  call void @use()
  call void @use()
  %t15 = load i8, ptr %k
  %t16 = zext i8 %t15 to i64
  %t17 = trunc i64 %t16 to i8
  %t18 = zext i8 %t17 to i64
  %t19 = load i64, ptr %m1
  %t14 = icmp slt i64 %t18, %t19
  br i1 %t14, label %b4, label %b5
b5:
  %t20 = load i8, ptr %k
  %t21 = add i8 %t20, 2
  store i8 %t21, ptr %k
  ret void
}
define void @f229(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 0
  store i32 %t3, ptr %s1
  store i64 2, ptr %i
  %m0 = alloca i16
  store i16 1, ptr %m0
  %m1 = alloca i32
  store i32 256, ptr %m1
  br label %b0
b0:
  %t4 = load i64, ptr %i
  %t5 = trunc i64 %t4 to i32
  %t6 = add i32 %t5, 3
  %t7 = zext i32 %t6 to i64
  store i64 %t7, ptr %i
  call void @use()
  %t9 = load i32, ptr %a.addr, align 1
  %t10 = sext i32 %t9 to i64
  %t11 = trunc i64 %t10 to i8
  %t8 = icmp sgt i8 %t11, 2
  br i1 %t8, label %b5, label %b2
b1:
  %t22 = load i64, ptr %i
  %t24 = load i64, ptr %i
  %t25 = trunc i64 %t24 to i8
  %t23 = icmp ult i8 %t25, -1
  br i1 %t23, label %b2, label %b5
b2:
  call void @use()
  %t13 = load i16, ptr %s1, align 1
  %t14 = sext i16 %t13 to i32
  %t15 = trunc i32 %t14 to i8
  %t16 = zext i8 %t15 to i32
  %t12 = icmp ult i32 %t16, 2
  br i1 %t12, label %b5, label %b4
b3:
  call void @use()
  call void @use()
  call void @use()
  %t27 = load i32, ptr %s1, align 1
  %t28 = sext i32 %t27 to i64
  %t26 = icmp ult i64 %t28, 2
  br i1 %t26, label %b6, label %b4
b4:
  call void @use()
  %t21 = call i32 @input()
  %t20 = icmp slt i32 %t21, 1
  br i1 %t20, label %b1, label %b6
b5:
  %t18 = load i32, ptr %s1, align 1
  %t19 = sext i32 %t18 to i64
  %t17 = icmp ult i64 %t19, 2
  br i1 %t17, label %b7, label %b2
b6:
  ret void
b7:
  ret void
}
define internal void @g230(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %a, 255
  store i32 %t2, ptr %s1
  store i32 0, ptr %i
  %m0 = alloca i16
  store i16 2, ptr %m0
  %m1 = alloca i8
  store i8 3, ptr %m1
  br label %b0
b0:
  %t4 = load i32, ptr %i
  %t5 = trunc i32 %t4 to i8
  %t6 = add i8 %t5, -1
  %t7 = zext i8 %t6 to i32
  store i32 %t7, ptr %i
  %t8 = zext i8 %t6 to i64
  %t9 = trunc i64 %t8 to i8
  %t10 = sext i8 %t9 to i16
  %t11 = load i8, ptr %m1
  %t12 = sext i8 %t11 to i16
  %t3 = icmp sge i16 %t10, %t12
  br i1 %t3, label %b4, label %b5
b1:
  %t13 = load i32, ptr %i
  call void @use()
  call void @use()
  %t15 = load i32, ptr %i
  %t16 = load i8, ptr %m1
  %t17 = sext i8 %t16 to i32
  %t14 = icmp ne i32 %t15, %t17
  br i1 %t14, label %b1, label %b2
b2:
  call void @use()
  %t19 = load i32, ptr %s0, align 1
  %t20 = zext i32 %t19 to i64
  %t21 = trunc i64 %t20 to i16
  %t18 = icmp ugt i16 %t21, 1
  br i1 %t18, label %b5, label %b4
b3:
  %t22 = load i32, ptr %i
  call void @use()
  br label %b5
b4:
  call void @use()
  br label %b5
b5:
  store i32 0, ptr %i
  ret void
}
define void @f230(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 127
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %b, 0
  store i32 %t5, ptr %s2
  store i32 0, ptr %i
  %m0 = alloca i32
  store i32 255, ptr %m0
  br label %b0
b0:
  %t6 = load i32, ptr %i
  call void @use()
  %t8 = load i32, ptr %i
  %t9 = trunc i32 %t8 to i16
  %t7 = icmp ugt i16 %t9, 255
  br i1 %t7, label %b1, label %b1
b1:
  %t10 = load i32, ptr %i
  %t11 = zext i32 %t10 to i64
  %t12 = add i64 %t11, 2
  %t13 = trunc i64 %t12 to i32
  store i32 %t13, ptr %i
  br label %b2
b2:
  call void @use()
  %t14 = load i32, ptr %i
  ret void
}
define void @f231(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 255
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 1
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i32 1, ptr %i
  store i8 2, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  br label %b2
b1:
  ret void
b2:
  call void @use()
  store i8 2, ptr %j
  %t7 = load i8, ptr %j
  %t8 = sext i8 %t7 to i32
  %t9 = add i32 %t8, 1
  %t10 = trunc i32 %t9 to i8
  store i8 %t10, ptr %j
  %t11 = zext i8 %t10 to i64
  %t12 = trunc i64 %t11 to i16
  %t13 = trunc i16 %t12 to i8
  %t14 = load i64, ptr %m0
  %t15 = trunc i64 %t14 to i8
  %t6 = icmp ne i8 %t15, %t13
  br i1 %t6, label %b3, label %b4
b3:
  %t16 = load i32, ptr %i
  %t17 = add i32 %t16, 255
  store i32 %t17, ptr %i
  ret void
b4:
  call void @use()
  %t19 = load i8, ptr %j
  %t20 = load i64, ptr %m1
  %t21 = trunc i64 %t20 to i8
  %t18 = icmp sge i8 %t19, %t21
  br i1 %t18, label %b5, label %b5
b5:
  ret void
}
define internal void @g232(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 0
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 1
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i32 127, ptr %i
  store i8 0, ptr %j
  store i8 -1, ptr %k
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i32
  store i32 3, ptr %m1
  br label %b0
b0:
  %t6 = load i8, ptr %k
  %t7 = add i8 %t6, 3
  store i8 %t7, ptr %k
  %t9 = load i8, ptr %k
  %t10 = load i8, ptr %m0
  %t8 = icmp uge i8 %t9, %t10
  br i1 %t8, label %b2, label %b5
b1:
  store i8 1, ptr %k
  %t18 = load i8, ptr %k
  %t19 = sext i8 %t18 to i32
  %t17 = icmp sge i32 3, %t19
  br i1 %t17, label %b3, label %b4
b2:
  %t11 = load i8, ptr %j
  %t12 = add i8 %t11, 3
  store i8 %t12, ptr %j
  call void @use()
  call void @use()
  %t14 = load i32, ptr %i
  %t15 = add i32 %t14, 3
  store i32 %t15, ptr %i
  %t16 = load i32, ptr %m1
  %t13 = icmp ugt i32 %t15, %t16
  br i1 %t13, label %b6, label %b5
b3:
  %t21 = load i32, ptr %i
  %t22 = trunc i32 %t21 to i16
  %t23 = load i32, ptr %m1
  %t24 = trunc i32 %t23 to i16
  %t20 = icmp sge i16 %t22, %t24
  br i1 %t20, label %b5, label %b4
b4:
  call void @use()
  %t26 = load i8, ptr %k
  %t27 = sext i8 %t26 to i64
  %t25 = icmp ne i64 %t27, 257
  br i1 %t25, label %b5, label %b6
b5:
  br label %b1
b6:
  call void @use()
  call void @use()
  ret void
}
define void @f232(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 127
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i64 0, ptr %i
  store i32 127, ptr %j
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  %t7 = load i64, ptr %i
  %t8 = trunc i64 %t7 to i32
  %t9 = add i32 %t8, 1
  %t10 = zext i32 %t9 to i64
  store i64 %t10, ptr %i
  call void @use()
  br label %b3
b1:
  %t15 = load i32, ptr %j
  %t16 = trunc i32 %t15 to i16
  %t17 = zext i16 %t16 to i32
  %t14 = icmp sgt i32 %t17, 3
  br i1 %t14, label %b3, label %b4
b2:
  call void @use()
  store i64 0, ptr %i
  br label %b2
b3:
  %t11 = load i64, ptr %i
  br label %b4
b4:
  %t12 = load i32, ptr %j
  %t13 = add i32 %t12, 3
  store i32 %t13, ptr %j
  ret void
}
define void @f233(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 255
  store i32 %t1, ptr %s0
  store i32 127, ptr %i
  %m0 = alloca i16
  store i16 1, ptr %m0
  br label %b0
b0:
  call void @use()
  %t2 = load i32, ptr %i
  %t3 = add i32 %t2, 3
  store i32 %t3, ptr %i
  %t5 = load i32, ptr %i
  %t6 = trunc i32 %t5 to i8
  %t7 = zext i8 %t6 to i64
  %t4 = icmp sgt i64 %t7, 2
  br i1 %t4, label %b2, label %b2
b1:
  call void @use()
  %t15 = load i32, ptr %i
  %t16 = trunc i32 %t15 to i8
  %t14 = icmp sle i8 -2, %t16
  br i1 %t14, label %b2, label %b3
b2:
  call void @use()
  %t9 = load i32, ptr %i
  %t10 = trunc i32 %t9 to i8
  %t11 = zext i8 %t10 to i64
  %t12 = load i16, ptr %m0
  %t13 = zext i16 %t12 to i64
  %t8 = icmp ne i64 %t11, %t13
  br i1 %t8, label %b1, label %b3
b3:
  call void @use()
  ret void
}
define void @f234(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 1
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i8 -2, ptr %i
  store i32 256, ptr %j
  %m0 = alloca i64
  store i64 257, ptr %m0
  br label %b0
b0:
  call void @use()
  %t4 = load i8, ptr %i
  %t5 = add i8 %t4, 1
  store i8 %t5, ptr %i
  %t7 = load i32, ptr %a.addr, align 1
  %t6 = icmp uge i32 %t7, 0
  br i1 %t6, label %b3, label %b3
b1:
  store i32 1, ptr %j
  call void @use()
  br label %b2
b2:
  call void @use()
  %t8 = load i32, ptr %j
  %t9 = trunc i32 %t8 to i8
  %t10 = add i8 %t9, 1
  %t11 = zext i8 %t10 to i32
  store i32 %t11, ptr %j
  call void @use()
  %t13 = load i8, ptr %i
  %t14 = zext i8 %t13 to i64
  %t15 = trunc i64 %t14 to i16
  %t12 = icmp sle i16 %t15, 0
  br i1 %t12, label %b3, label %b3
b3:
  call void @use()
  call void @use()
  ret void
}
define internal void @g235(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 1
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 1
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i8 127, ptr %i
  store i16 0, ptr %j
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  %t6 = load i8, ptr %i
  %t7 = zext i8 %t6 to i64
  %t8 = add i64 %t7, 1
  %t9 = trunc i64 %t8 to i8
  store i8 %t9, ptr %i
  call void @use()
  %t11 = load i16, ptr %s0, align 1
  %t12 = zext i16 %t11 to i32
  %t13 = trunc i32 %t12 to i8
  %t14 = zext i8 %t13 to i64
  %t10 = icmp slt i64 %t14, 1
  br i1 %t10, label %b2, label %b2
b1:
  %t18 = load i16, ptr %j
  %t19 = trunc i16 %t18 to i8
  %t20 = add i8 %t19, 3
  %t21 = sext i8 %t20 to i16
  store i16 %t21, ptr %j
  %t22 = trunc i16 %t21 to i8
  %t23 = zext i8 %t22 to i64
  %t24 = trunc i64 %t23 to i32
  %t17 = icmp sge i32 %t24, 3
  br i1 %t17, label %b2, label %b3
b2:
  %t16 = call i32 @input()
  %t15 = icmp slt i32 %t16, 3
  br i1 %t15, label %b3, label %b3
b3:
  br label %b3
b4:
  ret void
}
define void @f235(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 0
  store i32 %t3, ptr %s1
  store i16 254, ptr %i
  %m0 = alloca i32
  store i32 3, ptr %m0
  br label %b0
b0:
  %t4 = load i16, ptr %i
  %t5 = add i16 %t4, 256
  store i16 %t5, ptr %i
  call void @use()
  br label %b1
b1:
  call void @use()
  call void @use()
  call void @use()
  br label %b2
b2:
  %t7 = trunc i32 %b to i16
  %t8 = zext i16 %t7 to i64
  %t9 = trunc i64 %t8 to i32
  %t6 = icmp ult i32 %t9, 128
  br i1 %t6, label %b4, label %b4
b3:
  call void @g235(i32 1, i32 1)
  br label %b2
b4:
  ret void
}
define internal void @g236(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 0
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 255
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i8 2, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i32
  store i32 1, ptr %m0
  br label %b0
b0:
  %t6 = load i8, ptr %j
  %t7 = add i8 %t6, 2
  store i8 %t7, ptr %j
  %t9 = load i8, ptr %j
  %t10 = sext i8 %t9 to i64
  %t8 = icmp ugt i64 2, %t10
  br i1 %t8, label %b5, label %b3
b1:
  %t18 = load i8, ptr %i
  call void @use()
  %t20 = load i8, ptr %j
  %t19 = icmp ule i8 %t20, 2
  br i1 %t19, label %b6, label %b2
b2:
  br label %b1
b3:
  br label %b2
b4:
  call void @use()
  %t22 = load i8, ptr %j
  %t23 = sext i8 %t22 to i32
  %t24 = load i32, ptr %m0
  %t21 = icmp sge i32 %t24, %t23
  br i1 %t21, label %b2, label %b5
b5:
  %t11 = load i8, ptr %i
  %t12 = zext i8 %t11 to i64
  %t13 = add i64 %t12, 2
  %t14 = trunc i64 %t13 to i8
  store i8 %t14, ptr %i
  %t16 = load i32, ptr %a.addr, align 1
  %t17 = trunc i32 %t16 to i16
  %t15 = icmp ugt i16 %t17, 127
  br i1 %t15, label %b4, label %b6
b6:
  call void @use()
  ret void
}
define void @f236(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 127, ptr %i
  store i32 -1, ptr %j
  %m0 = alloca i32
  store i32 257, ptr %m0
  br label %b0
b0:
  call void @use()
  %t4 = load i32, ptr %i
  %t5 = sext i32 %t4 to i64
  %t6 = add i64 %t5, 255
  %t7 = trunc i64 %t6 to i32
  store i32 %t7, ptr %i
  %t8 = trunc i32 %t7 to i8
  %t3 = icmp ult i8 %t8, 4
  br i1 %t3, label %b3, label %b4
b1:
  call void @g236(i32 %b, i32 %a)
  br label %b3
b2:
  store i32 0, ptr %i
  %t13 = load i32, ptr %i
  call void @use()
  %t15 = load i32, ptr %i
  %t16 = sext i32 %t15 to i64
  %t17 = trunc i64 %t16 to i32
  %t14 = icmp uge i32 %t17, 1
  br i1 %t14, label %b4, label %b1
b3:
  %t9 = load i32, ptr %j
  %t10 = add i32 %t9, 256
  store i32 %t10, ptr %j
  %t12 = load i8, ptr %a.addr, align 1
  %t11 = icmp slt i8 %t12, 0
  br i1 %t11, label %b1, label %b4
b4:
  ret void
}
define void @f237(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 255
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  store i32 0, ptr %i
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  %t4 = load i32, ptr %i
  %t5 = add i32 %t4, 3
  store i32 %t5, ptr %i
  %t7 = zext i32 %a to i64
  %t6 = icmp sgt i64 %t7, 127
  br i1 %t6, label %b2, label %b2
b1:
  store i32 2, ptr %i
  br label %b2
b2:
  call void @use()
  ret void
}
define internal void @g238(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 1
  store i32 %t3, ptr %s1
  store i8 -1, ptr %i
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i16
  store i16 2, ptr %m1
  br label %b0
b0:
  %t5 = load i8, ptr %i
  %t6 = sext i8 %t5 to i16
  %t7 = zext i16 %t6 to i64
  %t8 = trunc i64 %t7 to i8
  %t9 = load i16, ptr %m1
  %t10 = trunc i16 %t9 to i8
  %t4 = icmp uge i8 %t8, %t10
  br i1 %t4, label %b3, label %b3
b1:
  call void @use()
  %t15 = load i8, ptr %i
  br label %b5
b2:
  call void @use()
  %t17 = call i32 @input()
  %t16 = icmp slt i32 %t17, 3
  br i1 %t16, label %b2, label %b6
b3:
  %t11 = load i8, ptr %i
  %t12 = zext i8 %t11 to i32
  %t13 = add i32 %t12, 3
  %t14 = trunc i32 %t13 to i8
  store i8 %t14, ptr %i
  br label %b1
b4:
  %t18 = load i8, ptr %i
  %t20 = load i8, ptr %s1, align 1
  %t19 = icmp ugt i8 %t20, 0
  br i1 %t19, label %b6, label %b3
b5:
  store i8 2, ptr %i
  call void @use()
  br label %b5
b6:
  call void @use()
  call void @use()
  call void @use()
  ret void
}
define void @f238(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 0, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  call void @use()
  store i32 0, ptr %i
  %t3 = icmp sgt i32 %a, 0
  br i1 %t3, label %b2, label %b3
b1:
  %t8 = load i32, ptr %j
  %t9 = add i32 %t8, 3
  store i32 %t9, ptr %j
  call void @g238(i32 2, i32 %b)
  %t11 = load i32, ptr %a.addr, align 1
  %t12 = trunc i32 %t11 to i16
  %t13 = trunc i16 %t12 to i8
  %t14 = zext i8 %t13 to i32
  %t10 = icmp sge i32 %t14, 127
  br i1 %t10, label %b2, label %b2
b2:
  call void @g238(i32 %a, i32 %a)
  %t5 = load i32, ptr %i
  %t6 = zext i32 %t5 to i64
  %t7 = load i64, ptr %m0
  %t4 = icmp sge i64 %t6, %t7
  br i1 %t4, label %b3, label %b1
b3:
  call void @g238(i32 255, i32 %b)
  ret void
}
define void @f239(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i16 127, ptr %i
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i64
  store i64 3, ptr %m1
  br label %b0
b0:
  %t5 = load i16, ptr %i
  %t6 = zext i16 %t5 to i64
  %t7 = add i64 %t6, 255
  %t8 = trunc i64 %t7 to i16
  store i16 %t8, ptr %i
  br label %b7
b1:
  br label %b7
b2:
  call void @use()
  %t10 = load i16, ptr %s1, align 1
  %t11 = sext i16 %t10 to i64
  %t9 = icmp sgt i64 %t11, 1
  br i1 %t9, label %b1, label %b7
b3:
  %t12 = load i16, ptr %i
  br label %b6
b4:
  call void @use()
  store i16 1, ptr %i
  br label %b1
b5:
  br label %b2
b6:
  call void @use()
  call void @use()
  %t14 = load i16, ptr %i
  %t15 = sext i16 %t14 to i64
  %t16 = load i64, ptr %m1
  %t13 = icmp ne i64 %t16, %t15
  br i1 %t13, label %b7, label %b7
b7:
  call void @use()
  ret void
}
define void @f240(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 255, ptr %i
  %m0 = alloca i64
  store i64 255, ptr %m0
  br label %b0
b0:
  store i32 0, ptr %i
  call void @use()
  %t3 = load i32, ptr %i
  %t4 = add i32 %t3, 1
  store i32 %t4, ptr %i
  %t6 = load i32, ptr %i
  %t7 = trunc i32 %t6 to i8
  %t5 = icmp ult i8 %t7, 2
  br i1 %t5, label %b7, label %b2
b1:
  call void @use()
  call void @use()
  %t15 = load i32, ptr %i
  %t14 = icmp eq i32 %t15, 256
  br i1 %t14, label %b3, label %b6
b2:
  call void @use()
  %t9 = load i32, ptr %i
  %t10 = trunc i32 %t9 to i16
  %t11 = zext i16 %t10 to i32
  %t12 = load i64, ptr %m0
  %t13 = trunc i64 %t12 to i32
  %t8 = icmp eq i32 %t11, %t13
  br i1 %t8, label %b4, label %b7
b3:
  %t17 = load i32, ptr %a.addr, align 1
  %t16 = icmp uge i32 %t17, 255
  br i1 %t16, label %b5, label %b3
b4:
  br label %b7
b5:
  store i32 1, ptr %i
  br label %b6
b6:
  store i32 0, ptr %i
  br label %b5
b7:
  call void @use()
  ret void
}
define internal void @g241(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %a, 1
  store i32 %t5, ptr %s2
  store i8 -1, ptr %i
  store i32 1, ptr %j
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  %t6 = load i8, ptr %i
  %t7 = add i8 %t6, 1
  store i8 %t7, ptr %i
  %t8 = load i32, ptr %j
  %t9 = add i32 %t8, 2
  store i32 %t9, ptr %j
  %t11 = trunc i32 %a to i16
  %t10 = icmp ule i16 %t11, 255
  br i1 %t10, label %b5, label %b5
b1:
  br label %b6
b2:
  call void @use()
  %t18 = load i8, ptr %i
  %t17 = icmp uge i8 %t18, 1
  br i1 %t17, label %b5, label %b3
b3:
  %t20 = load i8, ptr %s1, align 1
  %t21 = sext i8 %t20 to i16
  %t22 = zext i16 %t21 to i64
  %t19 = icmp sge i64 %t22, 3
  br i1 %t19, label %b4, label %b2
b4:
  call void @use()
  %t24 = load i8, ptr %s1, align 1
  %t23 = icmp sge i8 %t24, 3
  br i1 %t23, label %b6, label %b4
b5:
  %t12 = load i8, ptr %i
  %t14 = load i8, ptr %s1, align 1
  %t15 = zext i8 %t14 to i16
  %t16 = zext i16 %t15 to i64
  %t13 = icmp sge i64 %t16, 3
  br i1 %t13, label %b5, label %b6
b6:
  ret void
}
define void @f241(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 256
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 127
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i8 0, ptr %i
  store i32 2, ptr %j
  %m0 = alloca i16
  store i16 257, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  %t6 = load i8, ptr %i
  %t7 = add i8 %t6, 1
  store i8 %t7, ptr %i
  call void @use()
  %t9 = load i8, ptr %i
  %t8 = icmp sle i8 1, %t9
  br i1 %t8, label %b3, label %b5
b1:
  br label %b3
b2:
  call void @use()
  %t18 = sext i32 %b to i64
  %t17 = icmp eq i64 %t18, 255
  br i1 %t17, label %b4, label %b3
b3:
  %t10 = load i8, ptr %i
  %t11 = load i32, ptr %j
  %t12 = sext i32 %t11 to i64
  %t13 = add i64 %t12, 256
  %t14 = trunc i64 %t13 to i32
  store i32 %t14, ptr %j
  %t16 = load i8, ptr %s2, align 1
  %t15 = icmp slt i8 %t16, -1
  br i1 %t15, label %b7, label %b7
b4:
  br label %b5
b5:
  store i8 0, ptr %i
  store i32 2, ptr %j
  br label %b1
b6:
  call void @use()
  %t20 = load i8, ptr %i
  %t21 = zext i8 %t20 to i32
  %t19 = icmp eq i32 %t21, 3
  br i1 %t19, label %b7, label %b2
b7:
  ret void
}
define void @f242(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 0, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i32
  store i32 255, ptr %m1
  br label %b0
b0:
  %t3 = load i32, ptr %i
  %t4 = add i32 %t3, 1
  store i32 %t4, ptr %i
  %t5 = load i8, ptr %j
  %t6 = load i8, ptr %j
  %t7 = add i8 %t6, 1
  store i8 %t7, ptr %j
  %t9 = call i32 @input()
  %t8 = icmp slt i32 %t9, 3
  br i1 %t8, label %b2, label %b1
b1:
  call void @use()
  call void @use()
  %t11 = load i32, ptr %a.addr, align 1
  %t12 = trunc i32 %t11 to i8
  %t10 = icmp sge i8 %t12, -128
  br i1 %t10, label %b2, label %b1
b2:
  %t13 = load i32, ptr %i
  %t14 = sext i32 %t13 to i64
  %t15 = add i64 %t14, 255
  %t16 = trunc i64 %t15 to i32
  store i32 %t16, ptr %i
  store i8 0, ptr %j
  ret void
}
define internal void @g243(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i8
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 127
  store i32 %t2, ptr %s1
  %s2 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s2
  store i16 1, ptr %i
  store i8 2, ptr %j
  store i8 2, ptr %k
  %m0 = alloca i64
  store i64 255, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  call void @use()
  %t5 = load i8, ptr %k
  %t6 = add i8 %t5, -1
  store i8 %t6, ptr %k
  br label %b2
b1:
  call void @use()
  call void @use()
  %t15 = load i16, ptr %i
  %t16 = trunc i16 %t15 to i8
  %t17 = add i8 %t16, 2
  %t18 = sext i8 %t17 to i16
  store i16 %t18, ptr %i
  %t20 = trunc i32 %b to i8
  %t19 = icmp sgt i8 %t20, 127
  br i1 %t19, label %b3, label %b4
b2:
  call void @use()
  %t8 = load i8, ptr %j
  %t9 = sext i8 %t8 to i64
  %t10 = trunc i64 %t9 to i8
  %t7 = icmp ult i8 %t10, 0
  br i1 %t7, label %b4, label %b3
b3:
  call void @use()
  call void @use()
  %t12 = call i32 @input()
  %t11 = icmp slt i32 %t12, 2
  br i1 %t11, label %b4, label %b4
b4:
  %t13 = load i8, ptr %j
  %t14 = add i8 %t13, 1
  store i8 %t14, ptr %j
  ret void
}
define void @f243(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %k = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i64 127, ptr %i
  store i32 2, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i8
  store i8 2, ptr %m0
  %m1 = alloca i32
  store i32 256, ptr %m1
  br label %b0
b0:
  call void @use()
  %t3 = load i8, ptr %k
  %t4 = sext i8 %t3 to i32
  %t5 = add i32 %t4, 1
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %k
  %t7 = load i8, ptr %k
  %t9 = load i32, ptr %a.addr, align 1
  %t8 = icmp ugt i32 %t9, 255
  br i1 %t8, label %b1, label %b3
b1:
  %t10 = load i64, ptr %i
  %t11 = trunc i64 %t10 to i8
  %t12 = add i8 %t11, 0
  %t13 = sext i8 %t12 to i64
  store i64 %t13, ptr %i
  br label %b2
b2:
  %t17 = load i64, ptr %i
  %t16 = icmp sge i64 %t17, 0
  br i1 %t16, label %b3, label %b4
b3:
  call void @use()
  %t15 = load i32, ptr %a.addr, align 1
  %t14 = icmp ugt i32 %t15, 255
  br i1 %t14, label %b4, label %b4
b4:
  ret void
}
define void @f244(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 0
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  store i8 -1, ptr %i
  %m0 = alloca i32
  store i32 2, ptr %m0
  br label %b0
b0:
  %t4 = load i8, ptr %i
  %t5 = add i8 %t4, 1
  store i8 %t5, ptr %i
  call void @use()
  br label %b1
b1:
  %t7 = trunc i32 %b to i16
  %t6 = icmp sgt i16 %t7, 3
  br i1 %t6, label %b2, label %b2
b2:
  call void @use()
  ret void
}
define internal void @g245(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 0
  store i32 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %b, 255
  store i32 %t4, ptr %s2
  store i8 -2, ptr %i
  %m0 = alloca i64
  store i64 256, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  %t5 = load i8, ptr %i
  %t6 = add i8 %t5, 1
  store i8 %t6, ptr %i
  store i8 0, ptr %i
  %t8 = load i8, ptr %i
  %t9 = zext i8 %t8 to i16
  %t10 = trunc i16 %t9 to i8
  %t7 = icmp uge i8 %t10, 1
  br i1 %t7, label %b2, label %b1
b1:
  ret void
b2:
  ret void
}
define void @f245(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %k = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 255
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 256
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i8 1, ptr %i
  store i32 1, ptr %j
  store i8 127, ptr %k
  %m0 = alloca i64
  store i64 257, ptr %m0
  br label %b0
b0:
  %t7 = load i8, ptr %k
  %t8 = zext i8 %t7 to i64
  %t9 = trunc i64 %t8 to i32
  %t10 = trunc i32 %t9 to i16
  %t6 = icmp sge i16 %t10, 3
  br i1 %t6, label %b1, label %b2
b1:
  %t12 = call i32 @input()
  %t11 = icmp slt i32 %t12, 2
  br i1 %t11, label %b2, label %b2
b2:
  ret void
}
define internal void @g246(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i64 0, ptr %i
  %m0 = alloca i64
  store i64 256, ptr %m0
  %m1 = alloca i8
  store i8 0, ptr %m1
  br label %b0
b0:
  %t4 = load i64, ptr %i
  %t5 = add i64 %t4, 255
  store i64 %t5, ptr %i
  %t6 = trunc i64 %t5 to i16
  %t7 = trunc i16 %t6 to i8
  %t8 = zext i8 %t7 to i16
  %t3 = icmp ugt i16 %t8, 3
  br i1 %t3, label %b2, label %b2
b1:
  store i64 1, ptr %i
  call void @use()
  %t12 = load i64, ptr %i
  %t13 = trunc i64 %t12 to i16
  %t14 = zext i16 %t13 to i64
  %t15 = trunc i64 %t14 to i16
  %t11 = icmp eq i16 3, %t15
  br i1 %t11, label %b2, label %b1
b2:
  %t9 = load i64, ptr %i
  %t10 = add i64 %t9, 3
  store i64 %t10, ptr %i
  ret void
}
define void @f246(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i8 -2, ptr %i
  store i8 -1, ptr %j
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  %t3 = load i8, ptr %j
  %t4 = zext i8 %t3 to i32
  %t5 = add i32 %t4, 1
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %j
  call void @g246(i32 1, i32 3)
  br label %b1
b1:
  store i8 0, ptr %i
  store i8 0, ptr %j
  %t8 = load i8, ptr %i
  %t9 = zext i8 %t8 to i32
  %t10 = trunc i32 %t9 to i8
  %t7 = icmp ult i8 %t10, 0
  br i1 %t7, label %b2, label %b3
b2:
  %t12 = load i16, ptr %s0, align 1
  %t11 = icmp uge i16 %t12, 1
  br i1 %t11, label %b4, label %b5
b3:
  %t13 = load i8, ptr %i
  %t14 = load i8, ptr %j
  br label %b6
b4:
  store i8 0, ptr %i
  call void @use()
  %t20 = load i8, ptr %i
  %t21 = add i8 %t20, 1
  store i8 %t21, ptr %i
  %t23 = load i8, ptr %i
  %t24 = zext i8 %t23 to i16
  %t25 = load i64, ptr %m1
  %t26 = trunc i64 %t25 to i16
  %t22 = icmp eq i16 %t24, %t26
  br i1 %t22, label %b5, label %b1
b5:
  call void @g246(i32 2, i32 %a)
  call void @g246(i32 2, i32 0)
  %t28 = load i16, ptr %s0, align 1
  %t29 = sext i16 %t28 to i64
  %t30 = trunc i64 %t29 to i16
  %t27 = icmp slt i16 %t30, 1
  br i1 %t27, label %b7, label %b6
b6:
  %t16 = load i8, ptr %j
  %t17 = zext i8 %t16 to i32
  %t18 = load i64, ptr %m0
  %t19 = trunc i64 %t18 to i32
  %t15 = icmp sge i32 %t19, %t17
  br i1 %t15, label %b6, label %b2
b7:
  %t31 = load i8, ptr %i
  ret void
}
define internal void @g247(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i8 0, ptr %i
  store i8 -2, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i64
  store i64 255, ptr %m0
  %m1 = alloca i32
  store i32 257, ptr %m1
  br label %b0
b0:
  %t5 = load i32, ptr %k
  %t6 = add i32 %t5, 2
  store i32 %t6, ptr %k
  %t8 = load i8, ptr %i
  %t7 = icmp uge i8 %t8, 1
  br i1 %t7, label %b6, label %b4
b1:
  %t16 = load i8, ptr %i
  call void @use()
  %t18 = load i8, ptr %j
  %t17 = icmp ugt i8 %t18, 1
  br i1 %t17, label %b6, label %b4
b2:
  call void @use()
  call void @use()
  br label %b7
b3:
  call void @use()
  ret void
b4:
  call void @use()
  %t9 = load i8, ptr %j
  %t10 = add i8 %t9, -1
  store i8 %t10, ptr %j
  br label %b1
b5:
  call void @use()
  call void @use()
  %t20 = load i8, ptr %s0, align 1
  %t19 = icmp ne i8 %t20, 0
  br i1 %t19, label %b7, label %b2
b6:
  call void @use()
  %t11 = load i8, ptr %j
  %t13 = load i8, ptr %i
  %t14 = load i64, ptr %m0
  %t15 = trunc i64 %t14 to i8
  %t12 = icmp ne i8 %t13, %t15
  br i1 %t12, label %b7, label %b7
b7:
  ret void
}
define void @f247(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %b, 0
  store i32 %t5, ptr %s2
  store i8 1, ptr %i
  store i8 127, ptr %j
  store i8 -2, ptr %k
  %m0 = alloca i32
  store i32 257, ptr %m0
  br label %b0
b0:
  %t6 = load i8, ptr %k
  %t7 = zext i8 %t6 to i32
  %t8 = add i32 %t7, 1
  %t9 = trunc i32 %t8 to i8
  store i8 %t9, ptr %k
  call void @use()
  br label %b2
b1:
  call void @use()
  ret void
b2:
  store i8 2, ptr %k
  %t11 = load i8, ptr %j
  %t12 = load i32, ptr %m0
  %t13 = trunc i32 %t12 to i8
  %t10 = icmp sgt i8 %t13, %t11
  br i1 %t10, label %b3, label %b3
b3:
  call void @use()
  %t15 = trunc i32 %a to i8
  %t14 = icmp eq i8 %t15, 3
  br i1 %t14, label %b3, label %b4
b4:
  %t16 = load i8, ptr %i
  call void @use()
  ret void
}
define internal void @g248(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 256
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  store i32 1, ptr %i
  store i32 2, ptr %j
  store i32 255, ptr %k
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i8
  store i8 -1, ptr %m1
  br label %b0
b0:
  %t5 = load i8, ptr %s1, align 1
  %t6 = sext i8 %t5 to i16
  %t7 = sext i16 %t6 to i64
  %t4 = icmp ult i64 %t7, 256
  br i1 %t4, label %b3, label %b2
b1:
  %t27 = call i32 @input()
  %t26 = icmp slt i32 %t27, 3
  br i1 %t26, label %b3, label %b3
b2:
  %t8 = load i32, ptr %j
  %t9 = zext i32 %t8 to i64
  %t10 = add i64 %t9, 3
  %t11 = trunc i64 %t10 to i32
  store i32 %t11, ptr %j
  %t13 = load i32, ptr %k
  %t14 = add i32 %t13, 3
  store i32 %t14, ptr %k
  %t15 = sext i32 %t14 to i64
  %t16 = load i8, ptr %m0
  %t17 = zext i8 %t16 to i64
  %t12 = icmp slt i64 %t15, %t17
  br i1 %t12, label %b4, label %b3
b3:
  call void @use()
  call void @use()
  %t19 = load i8, ptr %s1, align 1
  %t20 = zext i8 %t19 to i32
  %t21 = sext i32 %t20 to i64
  %t18 = icmp ult i64 %t21, 256
  br i1 %t18, label %b4, label %b4
b4:
  %t22 = load i32, ptr %i
  %t23 = sext i32 %t22 to i64
  %t24 = add i64 %t23, 1
  %t25 = trunc i64 %t24 to i32
  store i32 %t25, ptr %i
  ret void
}
define void @f248(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i64
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 127
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i16 -1, ptr %i
  store i64 127, ptr %j
  store i32 256, ptr %k
  %m0 = alloca i8
  store i8 0, ptr %m0
  %m1 = alloca i64
  store i64 256, ptr %m1
  br label %b0
b0:
  call void @use()
  %t5 = load i64, ptr %j
  %t6 = trunc i64 %t5 to i8
  %t7 = zext i8 %t6 to i16
  %t4 = icmp eq i16 0, %t7
  br i1 %t4, label %b1, label %b4
b1:
  call void @use()
  br label %b2
b2:
  %t17 = load i32, ptr %k
  store i32 0, ptr %k
  br label %b2
b3:
  %t19 = trunc i32 %a to i16
  %t18 = icmp eq i16 %t19, 1
  br i1 %t18, label %b4, label %b5
b4:
  %t8 = load i64, ptr %j
  %t9 = trunc i64 %t8 to i8
  %t10 = add i8 %t9, 1
  %t11 = zext i8 %t10 to i64
  store i64 %t11, ptr %j
  %t13 = load i32, ptr %k
  %t14 = add i32 %t13, 1
  store i32 %t14, ptr %k
  %t15 = load i8, ptr %m0
  %t16 = zext i8 %t15 to i32
  %t12 = icmp ne i32 %t14, %t16
  br i1 %t12, label %b5, label %b5
b5:
  call void @use()
  store i32 0, ptr %k
  ret void
}
define void @f249(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i64 127, ptr %i
  store i16 256, ptr %j
  %m0 = alloca i16
  store i16 257, ptr %m0
  %m1 = alloca i8
  store i8 -1, ptr %m1
  br label %b0
b0:
  %t3 = load i64, ptr %i
  %t4 = add i64 %t3, 1
  store i64 %t4, ptr %i
  %t6 = load i8, ptr %s0, align 1
  %t5 = icmp uge i8 %t6, -1
  br i1 %t5, label %b2, label %b4
b1:
  call void @use()
  %t16 = load i8, ptr %s0, align 1
  %t17 = sext i8 %t16 to i64
  %t18 = trunc i64 %t17 to i32
  %t19 = trunc i32 %t18 to i8
  %t15 = icmp ne i8 %t19, 1
  br i1 %t15, label %b2, label %b5
b2:
  %t7 = load i16, ptr %j
  %t8 = add i16 %t7, 3
  store i16 %t8, ptr %j
  br label %b1
b3:
  %t21 = load i8, ptr %s0, align 1
  %t20 = icmp ne i8 %t21, 1
  br i1 %t20, label %b4, label %b2
b4:
  call void @use()
  %t9 = load i64, ptr %i
  %t10 = add i64 %t9, 256
  store i64 %t10, ptr %i
  %t12 = load i16, ptr %j
  %t13 = load i8, ptr %m1
  %t14 = sext i8 %t13 to i16
  %t11 = icmp sle i16 %t12, %t14
  br i1 %t11, label %b5, label %b5
b5:
  ret void
}
define void @f250(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 127
  store i32 %t3, ptr %s1
  store i8 0, ptr %i
  store i8 127, ptr %j
  %m0 = alloca i64
  store i64 257, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  %t5 = load i8, ptr %j
  %t6 = add i8 %t5, 1
  store i8 %t6, ptr %j
  %t4 = icmp sgt i8 %t6, -1
  br i1 %t4, label %b3, label %b1
b1:
  call void @use()
  br label %b2
b2:
  %t7 = load i8, ptr %i
  %t8 = sext i8 %t7 to i64
  %t9 = add i64 %t8, 2
  %t10 = trunc i64 %t9 to i8
  store i8 %t10, ptr %i
  br label %b4
b3:
  br label %b4
b4:
  %t11 = load i8, ptr %j
  %t13 = load i8, ptr %i
  %t14 = zext i8 %t13 to i64
  %t15 = trunc i64 %t14 to i32
  %t16 = sext i32 %t15 to i64
  %t12 = icmp ne i64 %t16, 254
  br i1 %t12, label %b2, label %b2
b5:
  call void @use()
  ret void
}
define internal void @g251(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 255
  store i32 %t1, ptr %s0
  store i64 0, ptr %i
  %m0 = alloca i32
  store i32 1, ptr %m0
  br label %b0
b0:
  %t2 = load i64, ptr %i
  %t3 = add i64 %t2, 1
  store i64 %t3, ptr %i
  call void @use()
  call void @use()
  %t4 = icmp sge i32 %b, 127
  br i1 %t4, label %b3, label %b4
b1:
  call void @use()
  %t10 = call i32 @input()
  %t9 = icmp slt i32 %t10, 1
  br i1 %t9, label %b2, label %b1
b2:
  %t11 = load i64, ptr %i
  br label %b1
b3:
  call void @use()
  %t6 = load i64, ptr %i
  %t7 = load i32, ptr %m0
  %t8 = sext i32 %t7 to i64
  %t5 = icmp ugt i64 %t8, %t6
  br i1 %t5, label %b3, label %b4
b4:
  call void @use()
  ret void
}
define void @f251(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i16 -1, ptr %i
  %m0 = alloca i32
  store i32 256, ptr %m0
  br label %b0
b0:
  %t4 = trunc i32 %b to i8
  %t5 = sext i8 %t4 to i64
  %t3 = icmp ugt i64 %t5, 1
  br i1 %t3, label %b5, label %b5
b1:
  store i16 0, ptr %i
  call void @g251(i32 256, i32 2)
  %t11 = icmp ugt i32 %b, 1
  br i1 %t11, label %b5, label %b6
b2:
  br label %b5
b3:
  br label %b6
b4:
  br label %b2
b5:
  call void @use()
  call void @use()
  %t6 = load i16, ptr %i
  %t7 = add i16 %t6, 256
  store i16 %t7, ptr %i
  %t9 = load i16, ptr %i
  %t8 = icmp sge i16 %t9, 4
  br i1 %t8, label %b6, label %b6
b6:
  %t10 = load i16, ptr %i
  call void @use()
  ret void
}
define internal void @g252(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  store i32 256, ptr %i
  store i32 2, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i16
  store i16 256, ptr %m0
  br label %b0
b0:
  %t3 = load i32, ptr %k
  %t4 = trunc i32 %t3 to i8
  %t5 = load i16, ptr %m0
  %t6 = trunc i16 %t5 to i8
  %t2 = icmp uge i8 %t4, %t6
  br i1 %t2, label %b4, label %b1
b1:
  %t7 = load i32, ptr %i
  call void @use()
  %t9 = load i32, ptr %j
  %t10 = add i32 %t9, 1
  store i32 %t10, ptr %j
  %t11 = trunc i32 %t10 to i16
  %t8 = icmp slt i16 %t11, 254
  br i1 %t8, label %b4, label %b2
b2:
  call void @use()
  call void @use()
  br label %b4
b3:
  call void @use()
  %t13 = load i32, ptr %i
  %t14 = zext i32 %t13 to i64
  %t15 = add i64 %t14, 1
  %t16 = trunc i64 %t15 to i32
  store i32 %t16, ptr %i
  %t12 = icmp sge i32 %t16, 256
  br i1 %t12, label %b4, label %b4
b4:
  call void @use()
  ret void
}
define void @f252(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %a, 255
  store i32 %t1, ptr %s0
  store i8 0, ptr %i
  store i8 0, ptr %j
  store i64 256, ptr %k
  %m0 = alloca i64
  store i64 255, ptr %m0
  br label %b0
b0:
  %t2 = load i64, ptr %k
  %t3 = add i64 %t2, 255
  store i64 %t3, ptr %k
  br label %b1
b1:
  call void @use()
  %t5 = load i64, ptr %k
  %t6 = trunc i64 %t5 to i32
  %t7 = sext i32 %t6 to i64
  %t8 = trunc i64 %t7 to i8
  %t4 = icmp ne i8 %t8, -1
  br i1 %t4, label %b7, label %b5
b2:
  %t17 = load i8, ptr %j
  %t18 = add i8 %t17, 3
  store i8 %t18, ptr %j
  %t20 = trunc i32 %b to i16
  %t21 = sext i16 %t20 to i32
  %t22 = trunc i32 %t21 to i16
  %t19 = icmp sge i16 %t22, 128
  br i1 %t19, label %b1, label %b7
b3:
  br label %b2
b4:
  call void @use()
  call void @use()
  call void @g252(i32 3, i32 %b)
  %t24 = load i64, ptr %k
  %t25 = load i64, ptr %m0
  %t23 = icmp sge i64 %t25, %t24
  br i1 %t23, label %b6, label %b3
b5:
  %t9 = load i8, ptr %i
  %t10 = add i8 %t9, 1
  store i8 %t10, ptr %i
  call void @use()
  ret void
b6:
  store i64 0, ptr %k
  %t27 = load i8, ptr %j
  %t26 = icmp uge i8 %t27, 0
  br i1 %t26, label %b7, label %b7
b7:
  %t11 = load i8, ptr %i
  %t12 = zext i8 %t11 to i64
  %t13 = add i64 %t12, 256
  %t14 = trunc i64 %t13 to i8
  store i8 %t14, ptr %i
  %t15 = load i8, ptr %j
  %t16 = add i8 %t15, 3
  store i8 %t16, ptr %j
  ret void
}
define internal void @g253(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %a, 127
  store i32 %t2, ptr %s1
  store i32 127, ptr %i
  store i8 0, ptr %j
  store i8 -1, ptr %k
  %m0 = alloca i32
  store i32 3, ptr %m0
  br label %b0
b0:
  call void @use()
  %t3 = load i8, ptr %k
  %t4 = add i8 %t3, 1
  store i8 %t4, ptr %k
  store i32 0, ptr %i
  %t6 = load i8, ptr %k
  %t7 = load i32, ptr %m0
  %t8 = trunc i32 %t7 to i8
  %t5 = icmp ugt i8 %t6, %t8
  br i1 %t5, label %b5, label %b6
b1:
  call void @use()
  %t25 = load i16, ptr %s0, align 1
  %t26 = zext i16 %t25 to i64
  %t24 = icmp sle i64 %t26, 255
  br i1 %t24, label %b2, label %b5
b2:
  call void @use()
  ret void
b3:
  %t27 = load i8, ptr %j
  call void @use()
  %t29 = load i8, ptr %j
  %t28 = icmp sle i8 %t29, -1
  br i1 %t28, label %b5, label %b5
b4:
  %t16 = load i8, ptr %k
  %t17 = zext i8 %t16 to i32
  %t18 = zext i32 %t17 to i64
  %t19 = trunc i64 %t18 to i16
  %t20 = load i32, ptr %m0
  %t21 = trunc i32 %t20 to i16
  %t15 = icmp ult i16 %t19, %t21
  br i1 %t15, label %b6, label %b5
b5:
  call void @use()
  %t9 = load i8, ptr %j
  %t11 = load i32, ptr %a.addr, align 1
  %t12 = trunc i32 %t11 to i16
  %t13 = trunc i16 %t12 to i8
  %t14 = sext i8 %t13 to i16
  %t10 = icmp ne i16 %t14, 255
  br i1 %t10, label %b6, label %b7
b6:
  call void @use()
  br label %b4
b7:
  %t22 = load i8, ptr %j
  %t23 = add i8 %t22, 1
  store i8 %t23, ptr %j
  store i8 0, ptr %k
  store i32 0, ptr %i
  ret void
}
define void @f253(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i8 0, ptr %i
  store i8 -1, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i16
  store i16 1, ptr %m0
  %m1 = alloca i64
  store i64 255, ptr %m1
  br label %b0
b0:
  br label %b6
b1:
  store i32 0, ptr %k
  %t12 = load i8, ptr %j
  %t13 = add i8 %t12, 1
  store i8 %t13, ptr %j
  %t15 = load i8, ptr %a.addr, align 1
  %t16 = zext i8 %t15 to i32
  %t14 = icmp sle i32 %t16, 255
  br i1 %t14, label %b2, label %b5
b2:
  call void @g253(i32 %a, i32 1)
  %t17 = load i8, ptr %i
  %t18 = zext i8 %t17 to i64
  %t19 = add i64 %t18, 1
  %t20 = trunc i64 %t19 to i8
  store i8 %t20, ptr %i
  %t22 = load i32, ptr %k
  %t23 = trunc i32 %t22 to i16
  %t21 = icmp slt i16 1, %t23
  br i1 %t21, label %b3, label %b4
b3:
  %t24 = load i32, ptr %k
  %t25 = add i32 %t24, 3
  store i32 %t25, ptr %k
  %t27 = load i8, ptr %a.addr, align 1
  %t26 = icmp sle i8 %t27, -1
  br i1 %t26, label %b5, label %b4
b4:
  %t8 = load i32, ptr %a.addr, align 1
  %t9 = trunc i32 %t8 to i8
  %t7 = icmp sle i8 %t9, -1
  br i1 %t7, label %b5, label %b5
b5:
  call void @use()
  br label %b6
b6:
  call void @g253(i32 256, i32 3)
  call void @g253(i32 2, i32 1)
  %t3 = load i32, ptr %k
  %t4 = add i32 %t3, 1
  store i32 %t4, ptr %k
  %t6 = load i8, ptr %a.addr, align 1
  %t5 = icmp sle i8 %t6, -1
  br i1 %t5, label %b4, label %b7
b7:
  %t10 = load i8, ptr %j
  %t11 = add i8 %t10, 0
  store i8 %t11, ptr %j
  ret void
}
define internal void @g254(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i32 256, ptr %i
  store i32 -1, ptr %j
  store i32 256, ptr %k
  %m0 = alloca i16
  store i16 257, ptr %m0
  %m1 = alloca i32
  store i32 257, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b2
b1:
  %t17 = load i32, ptr %j
  %t18 = zext i32 %t17 to i64
  %t19 = load i32, ptr %m1
  %t20 = sext i32 %t19 to i64
  %t16 = icmp uge i64 %t18, %t20
  br i1 %t16, label %b2, label %b1
b2:
  %t5 = load i32, ptr %j
  %t6 = trunc i32 %t5 to i8
  %t7 = add i8 %t6, 1
  %t8 = sext i8 %t7 to i32
  store i32 %t8, ptr %j
  %t9 = load i32, ptr %i
  %t10 = add i32 %t9, 1
  store i32 %t10, ptr %i
  br label %b3
b3:
  call void @use()
  %t11 = load i32, ptr %k
  %t12 = add i32 %t11, 1
  store i32 %t12, ptr %k
  %t13 = load i32, ptr %j
  %t15 = load i32, ptr %k
  %t14 = icmp sle i32 255, %t15
  br i1 %t14, label %b4, label %b3
b4:
  call void @use()
  call void @use()
  ret void
}
define void @f254(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 255
  store i32 %t3, ptr %s1
  store i8 1, ptr %i
  store i64 -1, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  %t4 = load i8, ptr %i
  call void @use()
  call void @use()
  %t6 = load i32, ptr %a.addr, align 1
  %t7 = zext i32 %t6 to i64
  %t5 = icmp eq i64 %t7, 255
  br i1 %t5, label %b2, label %b2
b1:
  %t14 = load i64, ptr %j
  %t15 = add i64 %t14, 1
  store i64 %t15, ptr %j
  %t17 = load i8, ptr %i
  %t18 = zext i8 %t17 to i16
  %t19 = trunc i16 %t18 to i8
  %t20 = sext i8 %t19 to i16
  %t21 = load i8, ptr %m0
  %t22 = sext i8 %t21 to i16
  %t16 = icmp ne i16 %t20, %t22
  br i1 %t16, label %b2, label %b3
b2:
  call void @use()
  call void @g254(i32 %b, i32 %b)
  %t9 = load i8, ptr %i
  %t10 = zext i8 %t9 to i32
  %t11 = add i32 %t10, 1
  %t12 = trunc i32 %t11 to i8
  store i8 %t12, ptr %i
  %t13 = trunc i32 %t11 to i16
  %t8 = icmp slt i16 %t13, 255
  br i1 %t8, label %b3, label %b2
b3:
  store i64 2, ptr %j
  ret void
}
define internal void @g255(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %b, 127
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 1
  store i32 %t4, ptr %s2
  store i8 -1, ptr %i
  %m0 = alloca i64
  store i64 3, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b2
b1:
  br label %b3
b2:
  call void @use()
  br label %b1
b3:
  call void @use()
  call void @use()
  ret void
}
define void @f255(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i32 2, ptr %i
  %m0 = alloca i8
  store i8 0, ptr %m0
  br label %b0
b0:
  %t5 = load i32, ptr %i
  %t6 = add i32 %t5, 3
  store i32 %t6, ptr %i
  %t8 = load i32, ptr %i
  %t7 = icmp uge i32 %t8, 1
  br i1 %t7, label %b4, label %b1
b1:
  call void @use()
  %t10 = load i16, ptr %s1, align 1
  %t11 = trunc i16 %t10 to i8
  %t9 = icmp ugt i8 %t11, 3
  br i1 %t9, label %b2, label %b1
b2:
  br label %b3
b3:
  %t14 = load i32, ptr %i
  %t15 = add i32 %t14, 255
  store i32 %t15, ptr %i
  %t17 = load i32, ptr %i
  %t18 = load i8, ptr %m0
  %t19 = zext i8 %t18 to i32
  %t16 = icmp sgt i32 %t17, %t19
  br i1 %t16, label %b4, label %b4
b4:
  %t12 = load i32, ptr %i
  %t13 = load i32, ptr %i
  ret void
}
define void @f256(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 127
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i8 -1, ptr %i
  %m0 = alloca i16
  store i16 3, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  %t7 = load i8, ptr %i
  %t8 = zext i8 %t7 to i64
  %t9 = add i64 %t8, 3
  %t10 = trunc i64 %t9 to i8
  store i8 %t10, ptr %i
  br label %b5
b1:
  call void @use()
  ret void
b2:
  br label %b1
b3:
  call void @use()
  call void @use()
  br label %b4
b4:
  %t11 = load i8, ptr %i
  %t12 = zext i8 %t11 to i32
  %t13 = add i32 %t12, 3
  %t14 = trunc i32 %t13 to i8
  store i8 %t14, ptr %i
  call void @use()
  %t16 = load i8, ptr %i
  %t17 = zext i8 %t16 to i32
  %t18 = trunc i32 %t17 to i8
  %t19 = load i32, ptr %m1
  %t20 = trunc i32 %t19 to i8
  %t15 = icmp uge i8 %t18, %t20
  br i1 %t15, label %b5, label %b1
b5:
  call void @use()
  ret void
}
define void @f257(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 255
  store i32 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %a, 256
  store i32 %t4, ptr %s2
  store i32 0, ptr %i
  store i8 0, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i64
  store i64 255, ptr %m0
  %m1 = alloca i16
  store i16 3, ptr %m1
  br label %b0
b0:
  call void @use()
  %t5 = load i8, ptr %j
  %t6 = add i8 %t5, 3
  store i8 %t6, ptr %j
  %t8 = load i32, ptr %i
  %t9 = sext i32 %t8 to i64
  %t10 = trunc i64 %t9 to i32
  %t11 = trunc i32 %t10 to i8
  %t7 = icmp ult i8 -1, %t11
  br i1 %t7, label %b2, label %b3
b1:
  call void @use()
  %t13 = load i8, ptr %k
  %t14 = add i8 %t13, 0
  store i8 %t14, ptr %k
  %t16 = load i8, ptr %j
  %t15 = icmp uge i8 -1, %t16
  br i1 %t15, label %b4, label %b2
b2:
  br label %b2
b3:
  %t12 = load i32, ptr %i
  br label %b2
b4:
  br label %b2
b5:
  store i32 0, ptr %i
  br label %b2
b6:
  call void @use()
  call void @use()
  %t17 = load i32, ptr %i
  %t18 = sext i32 %t17 to i64
  %t19 = add i64 %t18, 1
  %t20 = trunc i64 %t19 to i32
  store i32 %t20, ptr %i
  ret void
}
define void @f258(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i32 1, ptr %i
  store i8 -1, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  call void @use()
  br label %b5
b1:
  %t10 = load i8, ptr %j
  %t12 = load i8, ptr %j
  %t13 = zext i8 %t12 to i64
  %t14 = load i64, ptr %m0
  %t11 = icmp sge i64 %t13, %t14
  br i1 %t11, label %b5, label %b3
b2:
  call void @use()
  br label %b5
b3:
  %t15 = load i32, ptr %i
  %t16 = add i32 %t15, 1
  store i32 %t16, ptr %i
  %t18 = load i16, ptr %s0, align 1
  %t19 = zext i16 %t18 to i64
  %t20 = trunc i64 %t19 to i16
  %t17 = icmp ult i16 %t20, 3
  br i1 %t17, label %b7, label %b5
b4:
  %t22 = load i32, ptr %a.addr, align 1
  %t23 = trunc i32 %t22 to i8
  %t24 = zext i8 %t23 to i32
  %t25 = trunc i32 %t24 to i16
  %t21 = icmp ult i16 %t25, 127
  br i1 %t21, label %b6, label %b7
b5:
  %t5 = load i8, ptr %j
  %t6 = add i8 %t5, 1
  store i8 %t6, ptr %j
  %t8 = load i32, ptr %a.addr, align 1
  %t7 = icmp ult i32 %t8, 127
  br i1 %t7, label %b6, label %b6
b6:
  %t9 = load i32, ptr %i
  call void @use()
  br label %b2
b7:
  %t26 = load i32, ptr %i
  ret void
}
define internal void @g259(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %a, 256
  store i32 %t1, ptr %s0
  store i16 -1, ptr %i
  store i16 2, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  %t2 = load i16, ptr %j
  %t3 = add i16 %t2, 1
  store i16 %t3, ptr %j
  %t5 = load i32, ptr %s0, align 1
  %t4 = icmp uge i32 %t5, 128
  br i1 %t4, label %b2, label %b1
b1:
  %t6 = load i16, ptr %i
  %t7 = zext i16 %t6 to i32
  %t8 = add i32 %t7, 1
  %t9 = trunc i32 %t8 to i16
  store i16 %t9, ptr %i
  %t11 = load i16, ptr %i
  %t12 = trunc i16 %t11 to i8
  %t13 = sext i8 %t12 to i64
  %t14 = load i8, ptr %m0
  %t15 = zext i8 %t14 to i64
  %t10 = icmp ne i64 %t13, %t15
  br i1 %t10, label %b5, label %b1
b2:
  %t17 = load i32, ptr %s0, align 1
  %t16 = icmp uge i32 %t17, 128
  br i1 %t16, label %b2, label %b4
b3:
  %t21 = load i32, ptr %s0, align 1
  %t20 = icmp uge i32 %t21, 128
  br i1 %t20, label %b5, label %b5
b4:
  store i16 2, ptr %i
  %t19 = load i16, ptr %i
  %t18 = icmp sge i16 %t19, 3
  br i1 %t18, label %b5, label %b1
b5:
  ret void
}
define void @f259(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 127
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  store i8 0, ptr %i
  %m0 = alloca i32
  store i32 1, ptr %m0
  %m1 = alloca i64
  store i64 256, ptr %m1
  br label %b0
b0:
  %t4 = load i8, ptr %i
  %t5 = zext i8 %t4 to i32
  %t6 = add i32 %t5, 1
  %t7 = trunc i32 %t6 to i8
  store i8 %t7, ptr %i
  %t9 = load i8, ptr %s1, align 1
  %t10 = zext i8 %t9 to i32
  %t8 = icmp sge i32 %t10, 0
  br i1 %t8, label %b2, label %b2
b1:
  br label %b2
b2:
  ret void
}
define void @f260(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 -1, ptr %i
  %m0 = alloca i16
  store i16 1, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  %t4 = load i32, ptr %i
  %t3 = icmp eq i32 1, %t4
  br i1 %t3, label %b5, label %b1
b1:
  %t6 = load i32, ptr %i
  %t5 = icmp uge i32 %t6, 0
  br i1 %t5, label %b3, label %b2
b2:
  %t7 = load i32, ptr %i
  %t8 = add i32 %t7, 256
  store i32 %t8, ptr %i
  store i32 0, ptr %i
  store i32 0, ptr %i
  %t10 = call i32 @input()
  %t9 = icmp slt i32 %t10, 2
  br i1 %t9, label %b5, label %b3
b3:
  call void @use()
  %t12 = call i32 @input()
  %t11 = icmp slt i32 %t12, 2
  br i1 %t11, label %b6, label %b6
b4:
  %t14 = load i32, ptr %i
  %t15 = zext i32 %t14 to i64
  %t16 = trunc i64 %t15 to i32
  %t17 = load i16, ptr %m0
  %t18 = zext i16 %t17 to i32
  %t13 = icmp uge i32 %t16, %t18
  br i1 %t13, label %b6, label %b4
b5:
  store i32 1, ptr %i
  ret void
b6:
  ret void
}
define void @f261(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 255
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 255
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i8 127, ptr %i
  store i32 256, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i8
  store i8 2, ptr %m1
  br label %b0
b0:
  %t6 = load i8, ptr %i
  %t7 = add i8 %t6, 0
  store i8 %t7, ptr %i
  %t8 = load i8, ptr %k
  %t9 = add i8 %t8, 1
  store i8 %t9, ptr %k
  %t11 = load i8, ptr %k
  %t12 = zext i8 %t11 to i16
  %t10 = icmp sge i16 255, %t12
  br i1 %t10, label %b1, label %b4
b1:
  %t14 = load i32, ptr %j
  %t15 = sext i32 %t14 to i64
  %t16 = trunc i64 %t15 to i16
  %t17 = trunc i16 %t16 to i8
  %t13 = icmp slt i8 1, %t17
  br i1 %t13, label %b3, label %b4
b2:
  %t18 = load i32, ptr %j
  %t19 = load i32, ptr %j
  %t20 = add i32 %t19, 1
  store i32 %t20, ptr %j
  %t22 = load i32, ptr %s0, align 1
  %t21 = icmp ne i32 %t22, 127
  br i1 %t21, label %b3, label %b5
b3:
  call void @use()
  call void @use()
  br label %b2
b4:
  %t23 = load i8, ptr %i
  call void @use()
  %t25 = call i32 @input()
  %t24 = icmp slt i32 %t25, 2
  br i1 %t24, label %b5, label %b2
b5:
  call void @use()
  ret void
}
define void @f262(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 127, ptr %i
  %m0 = alloca i16
  store i16 257, ptr %m0
  br label %b0
b0:
  call void @use()
  call void @use()
  %t4 = load i32, ptr %a.addr, align 1
  %t5 = zext i32 %t4 to i64
  %t3 = icmp ule i64 %t5, 127
  br i1 %t3, label %b5, label %b7
b1:
  %t13 = load i32, ptr %i
  %t14 = trunc i32 %t13 to i8
  %t15 = sext i8 %t14 to i64
  %t16 = trunc i64 %t15 to i8
  %t17 = load i16, ptr %m0
  %t18 = trunc i16 %t17 to i8
  %t12 = icmp sgt i8 %t16, %t18
  br i1 %t12, label %b6, label %b2
b2:
  %t20 = load i32, ptr %a.addr, align 1
  %t21 = zext i32 %t20 to i64
  %t19 = icmp ule i64 %t21, 127
  br i1 %t19, label %b6, label %b6
b3:
  %t22 = load i32, ptr %i
  %t23 = load i32, ptr %i
  %t24 = zext i32 %t23 to i64
  %t25 = add i64 %t24, 1
  %t26 = trunc i64 %t25 to i32
  store i32 %t26, ptr %i
  %t28 = load i32, ptr %i
  %t29 = trunc i32 %t28 to i8
  %t27 = icmp sle i8 %t29, 3
  br i1 %t27, label %b4, label %b1
b4:
  br label %b5
b5:
  call void @use()
  br label %b6
b6:
  %t10 = load i32, ptr %i
  %t11 = zext i32 %t10 to i64
  %t9 = icmp ule i64 2, %t11
  br i1 %t9, label %b7, label %b7
b7:
  %t6 = load i32, ptr %i
  %t7 = add i32 %t6, 1
  store i32 %t7, ptr %i
  %t8 = load i32, ptr %i
  ret void
}
define internal void @g263(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i32 1, ptr %i
  store i32 -1, ptr %j
  %m0 = alloca i16
  store i16 256, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  call void @use()
  %t5 = load i32, ptr %i
  %t6 = trunc i32 %t5 to i8
  %t7 = add i8 %t6, 3
  %t8 = zext i8 %t7 to i32
  store i32 %t8, ptr %i
  %t10 = load i16, ptr %s0, align 1
  %t9 = icmp eq i16 %t10, 0
  br i1 %t9, label %b1, label %b2
b1:
  br label %b2
b2:
  call void @use()
  br label %b3
b3:
  call void @use()
  call void @use()
  %t11 = load i32, ptr %j
  %t12 = add i32 %t11, 2
  store i32 %t12, ptr %j
  ret void
}
define void @f263(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i8 127, ptr %i
  %m0 = alloca i32
  store i32 1, ptr %m0
  br label %b0
b0:
  call void @use()
  %t5 = load i8, ptr %i
  %t6 = add i8 %t5, 0
  store i8 %t6, ptr %i
  %t8 = load i8, ptr %s1, align 1
  %t7 = icmp slt i8 %t8, 1
  br i1 %t7, label %b4, label %b3
b1:
  %t12 = load i8, ptr %i
  br label %b5
b2:
  br label %b2
b3:
  call void @use()
  call void @use()
  br label %b5
b4:
  call void @use()
  %t10 = load i8, ptr %s1, align 1
  %t11 = sext i8 %t10 to i64
  %t9 = icmp ne i64 %t11, 1
  br i1 %t9, label %b4, label %b2
b5:
  call void @use()
  call void @use()
  ret void
}
define void @f264(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %a, 255
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i32 127, ptr %i
  store i64 254, ptr %j
  %m0 = alloca i16
  store i16 2, ptr %m0
  %m1 = alloca i8
  store i8 1, ptr %m1
  br label %b0
b0:
  %t7 = load i32, ptr %i
  br label %b4
b1:
  %t11 = load i32, ptr %i
  %t12 = add i32 %t11, 1
  store i32 %t12, ptr %i
  %t14 = load i64, ptr %j
  %t15 = trunc i64 %t14 to i32
  %t16 = add i32 %t15, 1
  %t17 = sext i32 %t16 to i64
  store i64 %t17, ptr %j
  %t18 = trunc i32 %t16 to i8
  %t13 = icmp eq i8 %t18, 2
  br i1 %t13, label %b5, label %b1
b2:
  call void @use()
  ret void
b3:
  %t20 = load i8, ptr %s2, align 1
  %t21 = sext i8 %t20 to i16
  %t22 = zext i16 %t21 to i32
  %t23 = trunc i32 %t22 to i16
  %t19 = icmp eq i16 %t23, 127
  br i1 %t19, label %b1, label %b4
b4:
  call void @use()
  call void @use()
  %t9 = load i64, ptr %j
  %t10 = trunc i64 %t9 to i16
  %t8 = icmp ne i16 2, %t10
  br i1 %t8, label %b5, label %b5
b5:
  ret void
}
define void @f265(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i16 254, ptr %i
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  call void @use()
  store i16 2, ptr %i
  call void @use()
  %t4 = load i16, ptr %i
  %t5 = add i16 %t4, 1
  store i16 %t5, ptr %i
  %t6 = sext i16 %t5 to i32
  %t7 = load i64, ptr %m0
  %t8 = trunc i64 %t7 to i32
  %t3 = icmp ne i32 %t6, %t8
  br i1 %t3, label %b2, label %b4
b1:
  br label %b4
b2:
  br label %b5
b3:
  call void @use()
  call void @use()
  %t19 = load i16, ptr %s0, align 1
  %t18 = icmp ult i16 %t19, 255
  br i1 %t18, label %b4, label %b7
b4:
  call void @use()
  %t10 = load i16, ptr %i
  %t11 = trunc i16 %t10 to i8
  %t12 = load i64, ptr %m0
  %t13 = trunc i64 %t12 to i8
  %t9 = icmp ult i8 %t11, %t13
  br i1 %t9, label %b5, label %b7
b5:
  call void @use()
  %t15 = load i16, ptr %i
  %t16 = zext i16 %t15 to i32
  %t14 = icmp sle i32 -1, %t16
  br i1 %t14, label %b6, label %b5
b6:
  call void @use()
  %t17 = load i16, ptr %i
  br label %b5
b7:
  ret void
}
define void @f266(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i64
  %k = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i16
  %t2 = add i32 %a, 1
  %t3 = trunc i32 %t2 to i16
  store i16 %t3, ptr %s1
  store i32 0, ptr %i
  store i64 254, ptr %j
  store i64 0, ptr %k
  %m0 = alloca i16
  store i16 256, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  br label %b2
b1:
  %t7 = load i32, ptr %a.addr, align 1
  %t6 = icmp ugt i32 %t7, 255
  br i1 %t6, label %b4, label %b3
b2:
  %t4 = load i64, ptr %k
  %t5 = add i64 %t4, 255
  store i64 %t5, ptr %k
  br label %b2
b3:
  call void @use()
  %t8 = icmp uge i32 %a, 255
  br i1 %t8, label %b1, label %b4
b4:
  call void @use()
  ret void
}
define void @f267(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 0
  store i32 %t1, ptr %s0
  store i8 -2, ptr %i
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  br label %b2
b1:
  %t2 = load i8, ptr %i
  %t3 = add i8 %t2, -1
  store i8 %t3, ptr %i
  call void @use()
  br label %b2
b2:
  ret void
}
define void @f268(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 0
  store i32 %t3, ptr %s1
  store i16 255, ptr %i
  %m0 = alloca i32
  store i32 3, ptr %m0
  %m1 = alloca i8
  store i8 3, ptr %m1
  br label %b0
b0:
  %t4 = load i16, ptr %i
  %t5 = add i16 %t4, 1
  store i16 %t5, ptr %i
  call void @use()
  %t7 = load i16, ptr %i
  %t8 = load i32, ptr %m0
  %t9 = trunc i32 %t8 to i16
  %t6 = icmp ult i16 %t7, %t9
  br i1 %t6, label %b2, label %b1
b1:
  br label %b2
b2:
  call void @use()
  ret void
}
define internal void @g269(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 1
  store i32 %t3, ptr %s1
  store i32 2, ptr %i
  %m0 = alloca i16
  store i16 2, ptr %m0
  %m1 = alloca i32
  store i32 255, ptr %m1
  br label %b0
b0:
  %t5 = load i32, ptr %i
  %t6 = trunc i32 %t5 to i8
  %t7 = zext i8 %t6 to i64
  %t8 = trunc i64 %t7 to i32
  %t4 = icmp slt i32 4, %t8
  br i1 %t4, label %b3, label %b2
b1:
  br label %b3
b2:
  %t10 = load i32, ptr %a.addr, align 1
  %t11 = trunc i32 %t10 to i16
  %t9 = icmp ne i16 %t11, 0
  br i1 %t9, label %b3, label %b3
b3:
  %t12 = load i32, ptr %i
  %t13 = trunc i32 %t12 to i8
  %t14 = add i8 %t13, 1
  %t15 = sext i8 %t14 to i32
  store i32 %t15, ptr %i
  ret void
}
define void @f269(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 127
  store i32 %t1, ptr %s0
  store i8 2, ptr %i
  store i8 -2, ptr %j
  %m0 = alloca i32
  store i32 3, ptr %m0
  br label %b0
b0:
  %t2 = load i8, ptr %i
  call void @g269(i32 255, i32 2)
  %t4 = load i8, ptr %i
  %t3 = icmp ult i8 %t4, 2
  br i1 %t3, label %b3, label %b6
b1:
  call void @use()
  %t22 = trunc i32 %b to i16
  %t21 = icmp ult i16 %t22, 127
  br i1 %t21, label %b5, label %b2
b2:
  %t5 = load i8, ptr %i
  %t6 = sext i8 %t5 to i32
  %t7 = add i32 %t6, 255
  %t8 = trunc i32 %t7 to i8
  store i8 %t8, ptr %i
  call void @use()
  %t10 = load i8, ptr %i
  %t11 = zext i8 %t10 to i64
  %t12 = trunc i64 %t11 to i8
  %t9 = icmp eq i8 1, %t12
  br i1 %t9, label %b7, label %b7
b3:
  %t13 = load i8, ptr %i
  br label %b4
b4:
  %t16 = load i8, ptr %j
  %t17 = zext i8 %t16 to i32
  %t18 = add i32 %t17, 1
  %t19 = trunc i32 %t18 to i8
  store i8 %t19, ptr %j
  call void @g269(i32 %a, i32 2)
  %t20 = icmp ult i32 %b, 127
  br i1 %t20, label %b1, label %b3
b5:
  call void @use()
  %t24 = load i8, ptr %i
  %t25 = sext i8 %t24 to i16
  %t26 = load i32, ptr %m0
  %t27 = trunc i32 %t26 to i16
  %t23 = icmp uge i16 %t25, %t27
  br i1 %t23, label %b1, label %b6
b6:
  %t15 = call i32 @input()
  %t14 = icmp slt i32 %t15, 3
  br i1 %t14, label %b7, label %b2
b7:
  store i8 1, ptr %i
  call void @use()
  ret void
}
define internal void @g270(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 255
  store i32 %t3, ptr %s1
  %s2 = alloca i32
  %t4 = add i32 %b, 0
  store i32 %t4, ptr %s2
  store i16 -1, ptr %i
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  call void @use()
  %t5 = load i16, ptr %i
  %t6 = zext i16 %t5 to i32
  %t7 = add i32 %t6, 255
  %t8 = trunc i32 %t7 to i16
  store i16 %t8, ptr %i
  %t10 = load i16, ptr %i
  %t11 = trunc i16 %t10 to i8
  %t9 = icmp eq i8 %t11, -2
  br i1 %t9, label %b3, label %b4
b1:
  %t16 = zext i32 %b to i64
  %t17 = trunc i64 %t16 to i32
  %t15 = icmp uge i32 %t17, 2
  br i1 %t15, label %b2, label %b1
b2:
  call void @use()
  call void @use()
  %t19 = zext i32 %b to i64
  %t20 = trunc i64 %t19 to i32
  %t18 = icmp uge i32 %t20, 2
  br i1 %t18, label %b4, label %b4
b3:
  %t13 = call i32 @input()
  %t12 = icmp slt i32 %t13, 3
  br i1 %t12, label %b4, label %b1
b4:
  %t14 = load i16, ptr %i
  ret void
}
define void @f270(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %b, 255
  store i32 %t1, ptr %s0
  store i8 -2, ptr %i
  store i16 2, ptr %j
  %m0 = alloca i32
  store i32 1, ptr %m0
  %m1 = alloca i64
  store i64 1, ptr %m1
  br label %b0
b0:
  %t2 = load i8, ptr %i
  %t3 = load i16, ptr %j
  %t4 = sext i16 %t3 to i64
  %t5 = add i64 %t4, 1
  %t6 = trunc i64 %t5 to i16
  store i16 %t6, ptr %j
  %t8 = load i32, ptr %a.addr, align 1
  %t9 = trunc i32 %t8 to i8
  %t7 = icmp ugt i8 %t9, 2
  br i1 %t7, label %b2, label %b2
b1:
  store i8 0, ptr %i
  %t12 = load i8, ptr %i
  %t13 = sext i8 %t12 to i32
  %t14 = add i32 %t13, 3
  %t15 = trunc i32 %t14 to i8
  store i8 %t15, ptr %i
  br label %b2
b2:
  %t11 = load i32, ptr %a.addr, align 1
  %t10 = icmp ugt i32 %t11, 2
  br i1 %t10, label %b1, label %b3
b3:
  call void @use()
  call void @use()
  br label %b1
b4:
  store i8 2, ptr %i
  call void @use()
  ret void
}
define internal void @g271(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %b, 256
  store i32 %t5, ptr %s2
  store i32 0, ptr %i
  store i32 127, ptr %j
  %m0 = alloca i32
  store i32 1, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  call void @use()
  call void @use()
  %t6 = icmp uge i32 %a, 255
  br i1 %t6, label %b2, label %b1
b1:
  %t7 = load i32, ptr %j
  %t8 = load i32, ptr %j
  %t9 = sext i32 %t8 to i64
  %t10 = add i64 %t9, 1
  %t11 = trunc i64 %t10 to i32
  store i32 %t11, ptr %j
  %t12 = icmp uge i32 %a, 255
  br i1 %t12, label %b2, label %b2
b2:
  call void @use()
  ret void
}
define void @f271(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 127
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %a, 0
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i32 2, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i32
  store i32 256, ptr %m1
  br label %b0
b0:
  %t6 = load i32, ptr %i
  call void @use()
  br label %b1
b1:
  %t7 = load i32, ptr %i
  %t8 = trunc i32 %t7 to i8
  %t9 = add i8 %t8, 0
  %t10 = sext i8 %t9 to i32
  store i32 %t10, ptr %i
  %t12 = load i32, ptr %i
  %t11 = icmp sgt i32 %t12, 1
  br i1 %t11, label %b2, label %b2
b2:
  %t14 = load i32, ptr %i
  %t15 = trunc i32 %t14 to i16
  %t16 = sext i16 %t15 to i32
  %t13 = icmp ne i32 2, %t16
  br i1 %t13, label %b3, label %b3
b3:
  call void @use()
  ret void
}
define void @f272(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  store i8 0, ptr %i
  %m0 = alloca i64
  store i64 257, ptr %m0
  br label %b0
b0:
  store i8 0, ptr %i
  %t2 = load i8, ptr %i
  %t3 = add i8 %t2, 2
  store i8 %t3, ptr %i
  %t5 = load i32, ptr %s0, align 1
  %t6 = trunc i32 %t5 to i8
  %t4 = icmp ne i8 %t6, 127
  br i1 %t4, label %b2, label %b1
b1:
  %t8 = load i8, ptr %i
  %t9 = load i64, ptr %m0
  %t10 = trunc i64 %t9 to i8
  %t7 = icmp ult i8 %t8, %t10
  br i1 %t7, label %b2, label %b2
b2:
  %t11 = load i8, ptr %i
  %t12 = zext i8 %t11 to i64
  %t13 = add i64 %t12, 1
  %t14 = trunc i64 %t13 to i8
  store i8 %t14, ptr %i
  call void @use()
  ret void
}
define void @f273(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %a, 1
  store i32 %t5, ptr %s2
  store i8 -1, ptr %i
  %m0 = alloca i32
  store i32 3, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  call void @use()
  %t7 = load i8, ptr %i
  %t6 = icmp sge i8 %t7, 3
  br i1 %t6, label %b1, label %b5
b1:
  %t8 = load i8, ptr %i
  %t9 = add i8 %t8, 2
  store i8 %t9, ptr %i
  call void @use()
  %t11 = load i8, ptr %i
  %t12 = sext i8 %t11 to i16
  %t13 = sext i16 %t12 to i64
  %t10 = icmp ne i64 2, %t13
  br i1 %t10, label %b2, label %b1
b2:
  %t19 = load i8, ptr %i
  %t20 = add i8 %t19, -1
  store i8 %t20, ptr %i
  br label %b2
b3:
  call void @use()
  store i8 0, ptr %i
  br label %b1
b4:
  store i8 0, ptr %i
  br label %b3
b5:
  %t15 = load i32, ptr %s2, align 1
  %t16 = trunc i32 %t15 to i16
  %t17 = zext i16 %t16 to i64
  %t18 = trunc i64 %t17 to i16
  %t14 = icmp ne i16 %t18, 3
  br i1 %t14, label %b4, label %b6
b6:
  %t21 = load i8, ptr %i
  call void @use()
  ret void
}
define internal void @g274(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i8 1, ptr %i
  store i16 0, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i64
  store i64 2, ptr %m1
  br label %b0
b0:
  call void @use()
  br label %b1
b1:
  %t6 = load i16, ptr %j
  %t7 = add i16 %t6, 3
  store i16 %t7, ptr %j
  %t8 = zext i16 %t7 to i64
  %t5 = icmp eq i64 %t8, 257
  br i1 %t5, label %b2, label %b2
b2:
  call void @use()
  ret void
}
define void @f274(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %a, 127
  store i32 %t2, ptr %s1
  store i8 -1, ptr %i
  store i32 0, ptr %j
  %m0 = alloca i64
  store i64 2, ptr %m0
  br label %b0
b0:
  %t3 = load i32, ptr %j
  %t4 = add i32 %t3, 1
  store i32 %t4, ptr %j
  call void @use()
  call void @use()
  %t6 = load i8, ptr %i
  %t5 = icmp sle i8 %t6, -2
  br i1 %t5, label %b2, label %b1
b1:
  store i32 2, ptr %j
  %t7 = load i8, ptr %i
  %t8 = add i8 %t7, 2
  store i8 %t8, ptr %i
  call void @use()
  %t10 = load i16, ptr %a.addr, align 1
  %t9 = icmp ult i16 %t10, 3
  br i1 %t9, label %b2, label %b2
b2:
  ret void
}
define void @f275(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 127
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i32 0, ptr %i
  store i8 0, ptr %j
  store i32 254, ptr %k
  %m0 = alloca i64
  store i64 2, ptr %m0
  %m1 = alloca i32
  store i32 3, ptr %m1
  br label %b0
b0:
  %t5 = load i8, ptr %j
  %t6 = zext i8 %t5 to i64
  %t7 = add i64 %t6, 256
  %t8 = trunc i64 %t7 to i8
  store i8 %t8, ptr %j
  %t9 = load i32, ptr %i
  %t10 = zext i32 %t9 to i64
  %t11 = add i64 %t10, 2
  %t12 = trunc i64 %t11 to i32
  store i32 %t12, ptr %i
  %t14 = load i8, ptr %j
  %t15 = zext i8 %t14 to i32
  %t16 = trunc i32 %t15 to i16
  %t17 = load i64, ptr %m0
  %t18 = trunc i64 %t17 to i16
  %t13 = icmp sle i16 %t18, %t16
  br i1 %t13, label %b3, label %b1
b1:
  store i32 0, ptr %i
  call void @use()
  %t20 = load i32, ptr %i
  %t21 = trunc i32 %t20 to i8
  %t22 = sext i8 %t21 to i64
  %t23 = trunc i64 %t22 to i32
  %t19 = icmp slt i32 %t23, 255
  br i1 %t19, label %b5, label %b6
b2:
  %t39 = load i32, ptr %k
  %t41 = load i8, ptr %j
  %t42 = zext i8 %t41 to i16
  %t43 = load i64, ptr %m0
  %t44 = trunc i64 %t43 to i16
  %t40 = icmp sgt i16 %t42, %t44
  br i1 %t40, label %b1, label %b4
b3:
  call void @use()
  %t25 = load i32, ptr %i
  %t24 = icmp ne i32 %t25, 1
  br i1 %t24, label %b4, label %b4
b4:
  call void @use()
  %t26 = load i32, ptr %k
  %t27 = add i32 %t26, 2
  store i32 %t27, ptr %k
  %t29 = load i32, ptr %i
  %t30 = sext i32 %t29 to i64
  %t31 = trunc i64 %t30 to i8
  %t32 = load i32, ptr %m1
  %t33 = trunc i32 %t32 to i8
  %t28 = icmp uge i8 %t33, %t31
  br i1 %t28, label %b3, label %b5
b5:
  %t35 = load i8, ptr %s0, align 1
  %t36 = sext i8 %t35 to i64
  %t37 = trunc i64 %t36 to i16
  %t38 = sext i16 %t37 to i32
  %t34 = icmp ult i32 %t38, 256
  br i1 %t34, label %b6, label %b2
b6:
  ret void
}
define internal void @g276(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %b, 1
  store i32 %t5, ptr %s2
  store i64 2, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i32
  store i32 1, ptr %m0
  %m1 = alloca i64
  store i64 257, ptr %m1
  br label %b0
b0:
  %t7 = load i32, ptr %s2, align 1
  %t8 = sext i32 %t7 to i64
  %t6 = icmp slt i64 %t8, 255
  br i1 %t6, label %b6, label %b5
b1:
  %t17 = load i64, ptr %i
  call void @use()
  %t19 = load i8, ptr %j
  %t20 = zext i8 %t19 to i32
  %t21 = trunc i32 %t20 to i8
  %t22 = sext i8 %t21 to i16
  %t23 = load i32, ptr %m0
  %t24 = trunc i32 %t23 to i16
  %t18 = icmp eq i16 %t24, %t22
  br i1 %t18, label %b6, label %b3
b2:
  call void @use()
  %t16 = call i32 @input()
  %t15 = icmp slt i32 %t16, 1
  br i1 %t15, label %b2, label %b6
b3:
  call void @use()
  store i64 0, ptr %i
  %t26 = load i64, ptr %i
  %t27 = add i64 %t26, 1
  store i64 %t27, ptr %i
  %t28 = trunc i64 %t27 to i8
  %t29 = load i32, ptr %m0
  %t30 = trunc i32 %t29 to i8
  %t25 = icmp ugt i8 %t28, %t30
  br i1 %t25, label %b5, label %b5
b4:
  br label %b2
b5:
  %t9 = load i8, ptr %j
  %t10 = load i64, ptr %i
  br label %b2
b6:
  call void @use()
  %t11 = load i8, ptr %j
  %t12 = zext i8 %t11 to i64
  %t13 = add i64 %t12, 2
  %t14 = trunc i64 %t13 to i8
  store i8 %t14, ptr %j
  ret void
}
define void @f276(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %k = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i32 127, ptr %i
  store i8 0, ptr %j
  store i8 1, ptr %k
  %m0 = alloca i16
  store i16 2, ptr %m0
  %m1 = alloca i16
  store i16 1, ptr %m1
  br label %b0
b0:
  %t3 = load i8, ptr %k
  %t4 = zext i8 %t3 to i32
  %t5 = add i32 %t4, 1
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %k
  store i8 0, ptr %k
  %t8 = load i8, ptr %k
  %t9 = zext i8 %t8 to i16
  %t10 = zext i16 %t9 to i64
  %t7 = icmp eq i64 %t10, 3
  br i1 %t7, label %b4, label %b2
b1:
  call void @g276(i32 %b, i32 3)
  %t23 = trunc i32 %a to i16
  %t24 = zext i16 %t23 to i64
  %t25 = trunc i64 %t24 to i32
  %t22 = icmp slt i32 %t25, 128
  br i1 %t22, label %b4, label %b3
b2:
  %t11 = load i8, ptr %k
  br label %b3
b3:
  br label %b3
b4:
  %t13 = load i32, ptr %a.addr, align 1
  %t14 = trunc i32 %t13 to i16
  %t15 = zext i16 %t14 to i64
  %t16 = trunc i64 %t15 to i32
  %t12 = icmp sgt i32 %t16, 1
  br i1 %t12, label %b5, label %b6
b5:
  %t18 = call i32 @input()
  %t17 = icmp slt i32 %t18, 1
  br i1 %t17, label %b5, label %b2
b6:
  call void @use()
  call void @use()
  store i32 2, ptr %i
  %t20 = load i8, ptr %k
  %t21 = zext i8 %t20 to i32
  %t19 = icmp eq i32 %t21, 4
  br i1 %t19, label %b7, label %b7
b7:
  call void @use()
  ret void
}
define void @f277(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i16
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  store i64 -1, ptr %i
  store i16 127, ptr %j
  store i8 0, ptr %k
  %m0 = alloca i32
  store i32 3, ptr %m0
  br label %b0
b0:
  br label %b1
b1:
  call void @use()
  call void @use()
  %t3 = load i64, ptr %i
  %t2 = icmp eq i64 254, %t3
  br i1 %t2, label %b2, label %b1
b2:
  %t4 = load i8, ptr %k
  %t5 = add i8 %t4, 0
  store i8 %t5, ptr %k
  br label %b4
b3:
  %t6 = icmp sge i32 %b, 256
  br i1 %t6, label %b4, label %b4
b4:
  ret void
}
define void @f278(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %k = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  %s1 = alloca i32
  %t2 = add i32 %b, 256
  store i32 %t2, ptr %s1
  %s2 = alloca i16
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s2
  store i32 2, ptr %i
  store i16 -1, ptr %j
  store i8 127, ptr %k
  %m0 = alloca i32
  store i32 1, ptr %m0
  br label %b0
b0:
  %t5 = load i8, ptr %k
  %t6 = add i8 %t5, -1
  store i8 %t6, ptr %k
  %t7 = load i16, ptr %j
  %t8 = trunc i16 %t7 to i8
  %t9 = add i8 %t8, 3
  %t10 = zext i8 %t9 to i16
  store i16 %t10, ptr %j
  %t12 = load i32, ptr %i
  %t13 = add i32 %t12, 255
  store i32 %t13, ptr %i
  %t14 = trunc i32 %t13 to i16
  %t15 = trunc i16 %t14 to i8
  %t16 = sext i8 %t15 to i64
  %t11 = icmp ule i64 0, %t16
  br i1 %t11, label %b1, label %b2
b1:
  %t17 = load i32, ptr %i
  br label %b1
b2:
  ret void
}
define void @f279(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 256
  store i32 %t1, ptr %s0
  store i64 0, ptr %i
  store i8 0, ptr %j
  store i32 254, ptr %k
  %m0 = alloca i32
  store i32 256, ptr %m0
  %m1 = alloca i8
  store i8 2, ptr %m1
  br label %b0
b0:
  %t3 = sext i32 %a to i64
  %t4 = trunc i64 %t3 to i8
  %t2 = icmp eq i8 %t4, 0
  br i1 %t2, label %b2, label %b1
b1:
  %t5 = load i32, ptr %k
  %t6 = add i32 %t5, 1
  store i32 %t6, ptr %k
  %t8 = load i64, ptr %i
  %t9 = trunc i64 %t8 to i16
  %t10 = load i8, ptr %m1
  %t11 = zext i8 %t10 to i16
  %t7 = icmp sge i16 %t9, %t11
  br i1 %t7, label %b2, label %b2
b2:
  call void @use()
  %t12 = load i8, ptr %j
  %t13 = zext i8 %t12 to i64
  %t14 = add i64 %t13, 3
  %t15 = trunc i64 %t14 to i8
  store i8 %t15, ptr %j
  ret void
}
define internal void @g280(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 255
  store i32 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 127
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i32 256, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i8
  store i8 3, ptr %m0
  br label %b0
b0:
  %t6 = load i32, ptr %i
  %t7 = add i32 %t6, 3
  store i32 %t7, ptr %i
  call void @use()
  %t9 = load i32, ptr %i
  %t8 = icmp ne i32 %t9, -1
  br i1 %t8, label %b2, label %b2
b1:
  call void @use()
  call void @use()
  br label %b2
b2:
  %t10 = load i8, ptr %j
  %t11 = zext i8 %t10 to i64
  %t12 = add i64 %t11, 255
  %t13 = trunc i64 %t12 to i8
  store i8 %t13, ptr %j
  call void @use()
  %t14 = icmp ult i32 %b, 0
  br i1 %t14, label %b4, label %b3
b3:
  call void @use()
  %t16 = load i8, ptr %j
  %t15 = icmp eq i8 %t16, -1
  br i1 %t15, label %b1, label %b4
b4:
  call void @use()
  ret void
}
define void @f280(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i8 0, ptr %i
  store i16 0, ptr %j
  %m0 = alloca i64
  store i64 257, ptr %m0
  br label %b0
b0:
  %t5 = load i16, ptr %j
  %t6 = add i16 %t5, 2
  store i16 %t6, ptr %j
  %t7 = load i8, ptr %i
  %t8 = sext i8 %t7 to i32
  %t9 = add i32 %t8, 256
  %t10 = trunc i32 %t9 to i8
  store i8 %t10, ptr %i
  call void @use()
  br label %b2
b1:
  call void @use()
  %t12 = zext i32 %b to i64
  %t11 = icmp eq i64 %t12, 0
  br i1 %t11, label %b3, label %b5
b2:
  br label %b5
b3:
  store i16 0, ptr %j
  call void @use()
  %t14 = trunc i32 %b to i8
  %t13 = icmp eq i8 %t14, 0
  br i1 %t13, label %b4, label %b4
b4:
  call void @g280(i32 0, i32 2)
  %t16 = load i16, ptr %j
  %t17 = zext i16 %t16 to i32
  %t18 = load i64, ptr %m0
  %t19 = trunc i64 %t18 to i32
  %t15 = icmp uge i32 %t17, %t19
  br i1 %t15, label %b5, label %b5
b5:
  ret void
}
define void @f281(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %b, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 256
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i8 0, ptr %i
  store i16 256, ptr %j
  %m0 = alloca i64
  store i64 256, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  call void @use()
  %t6 = load i16, ptr %j
  %t7 = load i32, ptr %m1
  %t8 = trunc i32 %t7 to i16
  %t5 = icmp ne i16 %t6, %t8
  br i1 %t5, label %b1, label %b2
b1:
  call void @use()
  %t9 = load i8, ptr %i
  %t10 = add i8 %t9, 1
  store i8 %t10, ptr %i
  %t12 = load i8, ptr %s0, align 1
  %t13 = zext i8 %t12 to i64
  %t14 = trunc i64 %t13 to i32
  %t11 = icmp sle i32 %t14, 0
  br i1 %t11, label %b2, label %b2
b2:
  ret void
}
define internal void @g282(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %b, 255
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %b, 127
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i8
  %t4 = add i32 %b, 0
  %t5 = trunc i32 %t4 to i8
  store i8 %t5, ptr %s2
  store i8 -1, ptr %i
  %m0 = alloca i32
  store i32 255, ptr %m0
  br label %b0
b0:
  %t6 = load i8, ptr %i
  %t7 = zext i8 %t6 to i64
  %t8 = add i64 %t7, 256
  %t9 = trunc i64 %t8 to i8
  store i8 %t9, ptr %i
  %t11 = load i8, ptr %i
  %t10 = icmp ne i8 %t11, 2
  br i1 %t10, label %b1, label %b6
b1:
  call void @use()
  %t13 = load i8, ptr %i
  %t14 = sext i8 %t13 to i64
  %t12 = icmp ugt i64 %t14, 0
  br i1 %t12, label %b3, label %b2
b2:
  br label %b7
b3:
  call void @use()
  %t17 = load i8, ptr %i
  %t16 = icmp ule i8 %t17, 0
  br i1 %t16, label %b4, label %b7
b4:
  call void @use()
  call void @use()
  %t18 = icmp sle i32 %a, 128
  br i1 %t18, label %b7, label %b6
b5:
  call void @use()
  %t20 = sext i32 %a to i64
  %t19 = icmp sle i64 %t20, 128
  br i1 %t19, label %b6, label %b6
b6:
  call void @use()
  %t15 = icmp sle i32 %a, 128
  br i1 %t15, label %b7, label %b7
b7:
  call void @use()
  ret void
}
define void @f282(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i8
  %t5 = add i32 %b, 127
  %t6 = trunc i32 %t5 to i8
  store i8 %t6, ptr %s2
  store i64 0, ptr %i
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  %t8 = load i32, ptr %a.addr, align 1
  %t9 = trunc i32 %t8 to i16
  %t7 = icmp ugt i16 %t9, 256
  br i1 %t7, label %b2, label %b5
b1:
  call void @use()
  %t25 = load i64, ptr %i
  %t26 = trunc i64 %t25 to i8
  %t27 = add i8 %t26, 1
  %t28 = zext i8 %t27 to i64
  store i64 %t28, ptr %i
  br label %b5
b2:
  %t10 = load i64, ptr %i
  %t12 = load i64, ptr %i
  %t11 = icmp ne i64 4, %t12
  br i1 %t11, label %b2, label %b3
b3:
  %t15 = load i64, ptr %i
  %t17 = load i64, ptr %i
  %t18 = trunc i64 %t17 to i32
  %t19 = trunc i32 %t18 to i8
  %t20 = sext i8 %t19 to i32
  %t21 = load i8, ptr %m0
  %t22 = sext i8 %t21 to i32
  %t16 = icmp sle i32 %t20, %t22
  br i1 %t16, label %b4, label %b5
b4:
  %t24 = call i32 @input()
  %t23 = icmp slt i32 %t24, 1
  br i1 %t23, label %b5, label %b4
b5:
  %t13 = load i64, ptr %i
  %t14 = add i64 %t13, 256
  store i64 %t14, ptr %i
  ret void
}
define void @f283(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i16 0, ptr %i
  %m0 = alloca i32
  store i32 257, ptr %m0
  br label %b0
b0:
  %t3 = load i16, ptr %i
  %t4 = trunc i16 %t3 to i8
  %t5 = add i8 %t4, 1
  %t6 = zext i8 %t5 to i16
  store i16 %t6, ptr %i
  %t7 = load i16, ptr %i
  %t8 = add i16 %t7, 1
  store i16 %t8, ptr %i
  call void @use()
  %t10 = load i16, ptr %i
  %t11 = trunc i16 %t10 to i8
  %t12 = zext i8 %t11 to i16
  %t13 = load i32, ptr %m0
  %t14 = trunc i32 %t13 to i16
  %t9 = icmp ule i16 %t12, %t14
  br i1 %t9, label %b4, label %b5
b1:
  call void @use()
  store i16 1, ptr %i
  br label %b4
b2:
  %t22 = load i16, ptr %i
  %t23 = zext i16 %t22 to i32
  %t21 = icmp sge i32 %t23, 257
  br i1 %t21, label %b4, label %b7
b3:
  call void @use()
  br label %b1
b4:
  store i16 0, ptr %i
  store i16 0, ptr %i
  %t16 = load i16, ptr %i
  %t15 = icmp eq i16 %t16, 254
  br i1 %t15, label %b1, label %b6
b5:
  call void @use()
  call void @use()
  %t18 = load i16, ptr %s0, align 1
  %t19 = trunc i16 %t18 to i8
  %t20 = sext i8 %t19 to i64
  %t17 = icmp ult i64 %t20, 3
  br i1 %t17, label %b6, label %b1
b6:
  store i16 1, ptr %i
  call void @use()
  ret void
b7:
  call void @use()
  ret void
}
define internal void @g284(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %a, 1
  store i32 %t1, ptr %s0
  store i32 0, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  br label %b0
b0:
  call void @use()
  %t3 = load i32, ptr %s0, align 1
  %t4 = trunc i32 %t3 to i16
  %t5 = sext i16 %t4 to i32
  %t2 = icmp eq i32 %t5, 0
  br i1 %t2, label %b1, label %b2
b1:
  %t6 = load i32, ptr %i
  %t7 = add i32 %t6, 256
  store i32 %t7, ptr %i
  call void @use()
  %t8 = load i32, ptr %i
  br label %b2
b2:
  ret void
}
define void @f284(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 0
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i16
  %t5 = add i32 %b, 255
  %t6 = trunc i32 %t5 to i16
  store i16 %t6, ptr %s2
  store i32 254, ptr %i
  store i8 -2, ptr %j
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i64
  store i64 256, ptr %m1
  br label %b0
b0:
  %t7 = load i32, ptr %i
  %t8 = zext i32 %t7 to i64
  %t9 = add i64 %t8, 1
  %t10 = trunc i64 %t9 to i32
  store i32 %t10, ptr %i
  call void @g284(i32 2, i32 2)
  %t12 = load i32, ptr %i
  %t13 = load i64, ptr %m1
  %t14 = trunc i64 %t13 to i32
  %t11 = icmp ule i32 %t12, %t14
  br i1 %t11, label %b2, label %b3
b1:
  %t21 = load i8, ptr %j
  br label %b3
b2:
  call void @use()
  %t15 = icmp slt i32 %b, 127
  br i1 %t15, label %b3, label %b3
b3:
  %t16 = load i32, ptr %i
  %t17 = load i8, ptr %j
  %t18 = zext i8 %t17 to i32
  %t19 = add i32 %t18, 1
  %t20 = trunc i32 %t19 to i8
  store i8 %t20, ptr %j
  ret void
}
define void @f285(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i8
  %s0 = alloca i32
  %t1 = add i32 %a, 127
  store i32 %t1, ptr %s0
  %s1 = alloca i8
  %t2 = add i32 %a, 0
  %t3 = trunc i32 %t2 to i8
  store i8 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %b, 255
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i32 2, ptr %i
  store i8 0, ptr %j
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i32
  store i32 1, ptr %m1
  br label %b0
b0:
  %t6 = load i8, ptr %j
  %t7 = add i8 %t6, 3
  store i8 %t7, ptr %j
  %t9 = load i32, ptr %i
  %t10 = sext i32 %t9 to i64
  %t8 = icmp ugt i64 3, %t10
  br i1 %t8, label %b1, label %b2
b1:
  br label %b1
b2:
  %t11 = load i32, ptr %i
  call void @use()
  ret void
}
define internal void @g286(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %j = alloca i64
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 127
  store i32 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %a, 127
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i16 0, ptr %i
  store i64 0, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i32
  store i32 257, ptr %m1
  br label %b0
b0:
  %t6 = load i16, ptr %i
  %t7 = trunc i16 %t6 to i8
  %t8 = add i8 %t7, -1
  %t9 = sext i8 %t8 to i16
  store i16 %t9, ptr %i
  %t10 = load i64, ptr %j
  %t11 = add i64 %t10, 255
  store i64 %t11, ptr %j
  %t13 = call i32 @input()
  %t12 = icmp slt i32 %t13, 1
  br i1 %t12, label %b1, label %b4
b1:
  call void @use()
  call void @use()
  br label %b4
b2:
  %t14 = load i32, ptr %k
  %t15 = add i32 %t14, 1
  store i32 %t15, ptr %k
  br label %b1
b3:
  %t17 = load i16, ptr %s2, align 1
  %t18 = zext i16 %t17 to i64
  %t16 = icmp sgt i64 %t18, 127
  br i1 %t16, label %b4, label %b4
b4:
  call void @use()
  call void @use()
  ret void
}
define void @f286(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i64 0, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i64
  store i64 257, ptr %m1
  br label %b0
b0:
  br label %b1
b1:
  call void @use()
  br label %b1
b2:
  %t3 = load i64, ptr %i
  %t4 = trunc i64 %t3 to i8
  %t5 = add i8 %t4, 1
  %t6 = sext i8 %t5 to i64
  store i64 %t6, ptr %i
  call void @g286(i32 255, i32 %b)
  br label %b2
b3:
  br label %b1
b4:
  ret void
}
define void @f287(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i16
  %s0 = alloca i32
  %t1 = add i32 %a, 0
  store i32 %t1, ptr %s0
  store i16 2, ptr %i
  %m0 = alloca i8
  store i8 0, ptr %m0
  br label %b0
b0:
  %t2 = load i16, ptr %i
  %t3 = add i16 %t2, 2
  store i16 %t3, ptr %i
  br label %b2
b1:
  call void @use()
  %t8 = call i32 @input()
  %t7 = icmp slt i32 %t8, 1
  br i1 %t7, label %b2, label %b2
b2:
  %t5 = load i16, ptr %i
  %t6 = trunc i16 %t5 to i8
  %t4 = icmp uge i8 %t6, 0
  br i1 %t4, label %b3, label %b1
b3:
  ret void
}
define internal void @g288(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i64 2, ptr %i
  store i8 -2, ptr %j
  %m0 = alloca i32
  store i32 256, ptr %m0
  %m1 = alloca i8
  store i8 -1, ptr %m1
  br label %b0
b0:
  %t5 = load i64, ptr %i
  %t6 = add i64 %t5, 256
  store i64 %t6, ptr %i
  %t7 = load i8, ptr %j
  %t9 = load i8, ptr %s0, align 1
  %t10 = sext i8 %t9 to i16
  %t11 = sext i16 %t10 to i64
  %t12 = trunc i64 %t11 to i8
  %t8 = icmp slt i8 %t12, 0
  br i1 %t8, label %b1, label %b1
b1:
  call void @use()
  %t14 = load i64, ptr %i
  %t15 = trunc i64 %t14 to i8
  %t16 = sext i8 %t15 to i64
  %t13 = icmp ne i64 %t16, 2
  br i1 %t13, label %b2, label %b5
b2:
  br label %b1
b3:
  call void @use()
  %t19 = load i8, ptr %j
  %t20 = zext i8 %t19 to i32
  %t21 = add i32 %t20, 255
  %t22 = trunc i32 %t21 to i8
  store i8 %t22, ptr %j
  %t24 = load i64, ptr %i
  %t23 = icmp eq i64 %t24, 2
  br i1 %t23, label %b2, label %b5
b4:
  call void @use()
  %t26 = load i64, ptr %i
  %t27 = trunc i64 %t26 to i32
  %t28 = sext i32 %t27 to i64
  %t29 = trunc i64 %t28 to i8
  %t30 = load i32, ptr %m0
  %t31 = trunc i32 %t30 to i8
  %t25 = icmp uge i8 %t29, %t31
  br i1 %t25, label %b5, label %b2
b5:
  store i64 1, ptr %i
  %t17 = load i8, ptr %j
  %t18 = add i8 %t17, -1
  store i8 %t18, ptr %j
  ret void
}
define void @f288(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i16
  %k = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %a, 127
  store i32 %t5, ptr %s2
  store i32 127, ptr %i
  store i16 0, ptr %j
  store i64 255, ptr %k
  %m0 = alloca i8
  store i8 2, ptr %m0
  br label %b0
b0:
  %t6 = load i64, ptr %k
  br label %b2
b1:
  call void @g288(i32 %b, i32 0)
  %t10 = trunc i32 %a to i16
  %t11 = trunc i16 %t10 to i8
  %t9 = icmp uge i8 %t11, 127
  br i1 %t9, label %b1, label %b2
b2:
  %t7 = load i32, ptr %i
  %t8 = add i32 %t7, 1
  store i32 %t8, ptr %i
  call void @use()
  ret void
}
define internal void @g289(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i8
  %k = alloca i16
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 127
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %b, 0
  store i32 %t5, ptr %s2
  store i64 2, ptr %i
  store i8 0, ptr %j
  store i16 1, ptr %k
  %m0 = alloca i8
  store i8 2, ptr %m0
  %m1 = alloca i8
  store i8 2, ptr %m1
  br label %b0
b0:
  %t7 = load i32, ptr %s2, align 1
  %t8 = zext i32 %t7 to i64
  %t6 = icmp uge i64 %t8, 255
  br i1 %t6, label %b1, label %b3
b1:
  %t9 = load i64, ptr %i
  call void @use()
  %t10 = load i8, ptr %j
  %t11 = sext i8 %t10 to i64
  %t12 = add i64 %t11, 1
  %t13 = trunc i64 %t12 to i8
  store i8 %t13, ptr %j
  %t15 = load i8, ptr %j
  %t14 = icmp ne i8 %t15, 2
  br i1 %t14, label %b3, label %b3
b2:
  %t17 = load i64, ptr %i
  %t18 = trunc i64 %t17 to i8
  %t19 = add i8 %t18, 1
  %t20 = zext i8 %t19 to i64
  store i64 %t20, ptr %i
  %t21 = sext i8 %t19 to i32
  %t16 = icmp sge i32 3, %t21
  br i1 %t16, label %b1, label %b3
b3:
  call void @use()
  ret void
}
define void @f289(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i8
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  store i8 0, ptr %i
  %m0 = alloca i16
  store i16 3, ptr %m0
  %m1 = alloca i64
  store i64 255, ptr %m1
  br label %b0
b0:
  %t3 = load i8, ptr %i
  %t4 = sext i8 %t3 to i64
  %t5 = add i64 %t4, 1
  %t6 = trunc i64 %t5 to i8
  store i8 %t6, ptr %i
  br label %b2
b1:
  %t7 = load i8, ptr %i
  %t9 = load i32, ptr %a.addr, align 1
  %t10 = trunc i32 %t9 to i8
  %t8 = icmp sgt i8 %t10, 2
  br i1 %t8, label %b2, label %b2
b2:
  call void @use()
  ret void
}
define void @f290(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %a, 256
  store i32 %t3, ptr %s1
  store i8 1, ptr %i
  %m0 = alloca i64
  store i64 1, ptr %m0
  br label %b0
b0:
  call void @use()
  store i8 2, ptr %i
  br label %b3
b1:
  br label %b4
b2:
  %t13 = load i8, ptr %a.addr, align 1
  %t14 = zext i8 %t13 to i32
  %t12 = icmp uge i32 %t14, 128
  br i1 %t12, label %b3, label %b4
b3:
  %t4 = load i8, ptr %i
  %t5 = add i8 %t4, 2
  store i8 %t5, ptr %i
  %t7 = load i8, ptr %i
  %t8 = sext i8 %t7 to i32
  %t9 = trunc i32 %t8 to i8
  %t6 = icmp sgt i8 %t9, 2
  br i1 %t6, label %b4, label %b4
b4:
  call void @use()
  %t10 = load i8, ptr %i
  %t11 = add i8 %t10, 3
  store i8 %t11, ptr %i
  ret void
}
define void @f291(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i32 256, ptr %i
  %m0 = alloca i64
  store i64 257, ptr %m0
  br label %b0
b0:
  call void @use()
  %t3 = load i32, ptr %i
  %t4 = add i32 %t3, 1
  store i32 %t4, ptr %i
  %t6 = load i32, ptr %a.addr, align 1
  %t5 = icmp ugt i32 %t6, 256
  br i1 %t5, label %b4, label %b1
b1:
  call void @use()
  %t8 = load i32, ptr %i
  %t9 = trunc i32 %t8 to i8
  %t10 = load i64, ptr %m0
  %t11 = trunc i64 %t10 to i8
  %t7 = icmp eq i8 %t11, %t9
  br i1 %t7, label %b4, label %b5
b2:
  %t17 = load i32, ptr %a.addr, align 1
  %t18 = zext i32 %t17 to i64
  %t19 = trunc i64 %t18 to i32
  %t16 = icmp ugt i32 %t19, 256
  br i1 %t16, label %b7, label %b6
b3:
  %t25 = load i32, ptr %i
  br label %b2
b4:
  store i32 2, ptr %i
  call void @use()
  br label %b5
b5:
  call void @use()
  call void @use()
  call void @use()
  %t13 = load i32, ptr %a.addr, align 1
  %t14 = trunc i32 %t13 to i8
  %t15 = sext i8 %t14 to i16
  %t12 = icmp ugt i16 %t15, 256
  br i1 %t12, label %b1, label %b2
b6:
  %t21 = load i32, ptr %i
  %t22 = trunc i32 %t21 to i8
  %t23 = zext i8 %t22 to i32
  %t24 = trunc i32 %t23 to i16
  %t20 = icmp ne i16 %t24, 1
  br i1 %t20, label %b3, label %b3
b7:
  call void @use()
  store i32 1, ptr %i
  ret void
}
define internal void @g292(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i32
  %s0 = alloca i16
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  %s2 = alloca i32
  %t5 = add i32 %b, 1
  store i32 %t5, ptr %s2
  store i64 127, ptr %i
  store i32 256, ptr %j
  %m0 = alloca i16
  store i16 255, ptr %m0
  %m1 = alloca i64
  store i64 2, ptr %m1
  br label %b0
b0:
  call void @use()
  %t7 = load i64, ptr %i
  %t8 = trunc i64 %t7 to i32
  %t9 = trunc i32 %t8 to i16
  %t6 = icmp slt i16 %t9, 256
  br i1 %t6, label %b6, label %b4
b1:
  call void @use()
  %t28 = load i64, ptr %i
  %t27 = icmp ugt i64 %t28, 3
  br i1 %t27, label %b2, label %b3
b2:
  %t20 = load i8, ptr %s2, align 1
  %t21 = sext i8 %t20 to i32
  %t19 = icmp sge i32 %t21, 0
  br i1 %t19, label %b3, label %b5
b3:
  %t22 = load i64, ptr %i
  %t23 = trunc i64 %t22 to i8
  %t24 = add i8 %t23, 0
  %t25 = zext i8 %t24 to i64
  store i64 %t25, ptr %i
  call void @use()
  %t26 = load i64, ptr %i
  br label %b7
b4:
  call void @use()
  call void @use()
  %t11 = load i32, ptr %j
  %t12 = add i32 %t11, 255
  store i32 %t12, ptr %j
  %t13 = trunc i32 %t12 to i8
  %t14 = zext i8 %t13 to i32
  %t15 = load i64, ptr %m1
  %t16 = trunc i64 %t15 to i32
  %t10 = icmp sge i32 %t16, %t14
  br i1 %t10, label %b7, label %b2
b5:
  br label %b6
b6:
  call void @use()
  call void @use()
  %t17 = load i64, ptr %i
  %t18 = add i64 %t17, 255
  store i64 %t18, ptr %i
  br label %b7
b7:
  ret void
}
define void @f292(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i64
  %k = alloca i64
  %s0 = alloca i32
  %t1 = add i32 %a, 255
  store i32 %t1, ptr %s0
  store i64 1, ptr %i
  store i64 0, ptr %j
  store i64 254, ptr %k
  %m0 = alloca i16
  store i16 255, ptr %m0
  %m1 = alloca i64
  store i64 2, ptr %m1
  br label %b0
b0:
  br label %b2
b1:
  call void @g292(i32 255, i32 0)
  br label %b1
b2:
  call void @g292(i32 2, i32 %a)
  ret void
}
define void @f293(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i32
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 1
  store i32 %t1, ptr %s0
  store i32 255, ptr %i
  store i32 256, ptr %j
  store i32 127, ptr %k
  %m0 = alloca i64
  store i64 3, ptr %m0
  br label %b0
b0:
  %t2 = load i32, ptr %j
  %t3 = sext i32 %t2 to i64
  %t4 = add i64 %t3, 255
  %t5 = trunc i64 %t4 to i32
  store i32 %t5, ptr %j
  call void @use()
  %t7 = load i32, ptr %i
  %t8 = add i32 %t7, 1
  store i32 %t8, ptr %i
  %t9 = trunc i32 %t8 to i16
  %t6 = icmp ule i16 %t9, 0
  br i1 %t6, label %b2, label %b1
b1:
  store i32 0, ptr %k
  call void @use()
  %t10 = load i32, ptr %k
  %t11 = add i32 %t10, 255
  store i32 %t11, ptr %k
  %t13 = load i32, ptr %j
  %t14 = trunc i32 %t13 to i16
  %t15 = sext i16 %t14 to i32
  %t16 = trunc i32 %t15 to i8
  %t17 = load i64, ptr %m0
  %t18 = trunc i64 %t17 to i8
  %t12 = icmp ule i8 %t16, %t18
  br i1 %t12, label %b5, label %b2
b2:
  %t20 = load i32, ptr %i
  %t21 = zext i32 %t20 to i64
  %t22 = trunc i64 %t21 to i32
  %t19 = icmp slt i32 -1, %t22
  br i1 %t19, label %b4, label %b4
b3:
  call void @use()
  %t26 = call i32 @input()
  %t25 = icmp slt i32 %t26, 2
  br i1 %t25, label %b5, label %b5
b4:
  store i32 0, ptr %i
  %t24 = load i32, ptr %k
  %t23 = icmp sgt i32 %t24, 2
  br i1 %t23, label %b4, label %b5
b5:
  store i32 0, ptr %i
  ret void
}
define internal void @g294(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %s0 = alloca i16
  %t1 = add i32 %a, 0
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %b, 1
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i8 -1, ptr %i
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i32
  store i32 2, ptr %m1
  br label %b0
b0:
  call void @use()
  call void @use()
  %t6 = load i8, ptr %i
  %t7 = add i8 %t6, 1
  store i8 %t7, ptr %i
  %t8 = zext i8 %t7 to i16
  %t9 = load i8, ptr %m0
  %t10 = sext i8 %t9 to i16
  %t5 = icmp eq i16 %t8, %t10
  br i1 %t5, label %b1, label %b4
b1:
  br label %b2
b2:
  call void @use()
  %t13 = call i32 @input()
  %t12 = icmp slt i32 %t13, 2
  br i1 %t12, label %b4, label %b5
b3:
  store i8 1, ptr %i
  %t15 = trunc i32 %b to i8
  %t16 = zext i8 %t15 to i16
  %t17 = zext i16 %t16 to i32
  %t14 = icmp uge i32 %t17, 2
  br i1 %t14, label %b4, label %b4
b4:
  %t11 = load i8, ptr %i
  br label %b3
b5:
  ret void
}
define void @f294(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i16
  %s0 = alloca i16
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  %s1 = alloca i16
  %t3 = add i32 %a, 0
  %t4 = trunc i32 %t3 to i16
  store i16 %t4, ptr %s1
  store i8 1, ptr %i
  store i16 0, ptr %j
  %m0 = alloca i16
  store i16 2, ptr %m0
  br label %b0
b0:
  store i16 2, ptr %j
  %t5 = load i8, ptr %i
  br label %b3
b1:
  call void @use()
  br label %b1
b2:
  call void @use()
  %t12 = trunc i32 %a to i16
  %t11 = icmp uge i16 %t12, 256
  br i1 %t11, label %b4, label %b4
b3:
  %t6 = load i16, ptr %j
  %t7 = zext i16 %t6 to i64
  %t8 = add i64 %t7, 3
  %t9 = trunc i64 %t8 to i16
  store i16 %t9, ptr %j
  br label %b4
b4:
  %t10 = load i16, ptr %j
  ret void
}
define void @f295(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i16
  %k = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %a, 256
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i64 254, ptr %i
  store i16 256, ptr %j
  store i32 2, ptr %k
  %m0 = alloca i16
  store i16 256, ptr %m0
  br label %b0
b0:
  store i32 1, ptr %k
  call void @use()
  %t6 = call i32 @input()
  %t5 = icmp slt i32 %t6, 3
  br i1 %t5, label %b1, label %b1
b1:
  call void @use()
  call void @use()
  %t8 = load i8, ptr %s0, align 1
  %t9 = sext i8 %t8 to i32
  %t7 = icmp ule i32 %t9, 3
  br i1 %t7, label %b1, label %b3
b2:
  %t10 = load i16, ptr %j
  br label %b2
b3:
  ret void
}
define internal void @g296(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i8
  %j = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 0
  store i32 %t1, ptr %s0
  store i8 -1, ptr %i
  store i32 -1, ptr %j
  %m0 = alloca i8
  store i8 1, ptr %m0
  %m1 = alloca i8
  store i8 3, ptr %m1
  br label %b0
b0:
  call void @use()
  call void @use()
  %t3 = load i32, ptr %j
  %t4 = zext i32 %t3 to i64
  %t5 = trunc i64 %t4 to i8
  %t6 = sext i8 %t5 to i64
  %t2 = icmp ult i64 254, %t6
  br i1 %t2, label %b2, label %b4
b1:
  call void @use()
  call void @use()
  call void @use()
  %t12 = zext i32 %a to i64
  %t11 = icmp sge i64 %t12, 128
  br i1 %t11, label %b3, label %b2
b2:
  call void @use()
  br label %b2
b3:
  call void @use()
  store i32 0, ptr %j
  %t14 = sext i32 %b to i64
  %t13 = icmp sle i64 %t14, 2
  br i1 %t13, label %b4, label %b4
b4:
  %t7 = load i32, ptr %j
  %t8 = trunc i32 %t7 to i8
  %t9 = add i8 %t8, -1
  %t10 = zext i8 %t9 to i32
  store i32 %t10, ptr %j
  ret void
}
define void @f296(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i64
  %k = alloca i32
  %s0 = alloca i32
  %t1 = add i32 %b, 256
  store i32 %t1, ptr %s0
  store i32 -1, ptr %i
  store i64 0, ptr %j
  store i32 0, ptr %k
  %m0 = alloca i32
  store i32 2, ptr %m0
  %m1 = alloca i64
  store i64 2, ptr %m1
  br label %b0
b0:
  %t2 = load i64, ptr %j
  %t3 = add i64 %t2, 1
  store i64 %t3, ptr %j
  %t5 = load i32, ptr %i
  %t4 = icmp eq i32 %t5, 254
  br i1 %t4, label %b4, label %b1
b1:
  %t6 = load i32, ptr %i
  %t7 = sext i32 %t6 to i64
  %t8 = add i64 %t7, 1
  %t9 = trunc i64 %t8 to i32
  store i32 %t9, ptr %i
  call void @use()
  %t11 = load i32, ptr %k
  %t12 = load i32, ptr %m0
  %t10 = icmp sle i32 %t11, %t12
  br i1 %t10, label %b2, label %b5
b2:
  call void @use()
  %t16 = load i64, ptr %j
  %t17 = trunc i64 %t16 to i32
  %t15 = icmp slt i32 %t17, 0
  br i1 %t15, label %b6, label %b1
b3:
  call void @g296(i32 1, i32 %b)
  %t25 = load i64, ptr %j
  %t26 = trunc i64 %t25 to i8
  %t27 = sext i8 %t26 to i16
  %t28 = zext i16 %t27 to i32
  %t29 = load i32, ptr %m0
  %t24 = icmp sge i32 %t28, %t29
  br i1 %t24, label %b2, label %b3
b4:
  store i32 0, ptr %i
  %t14 = load i64, ptr %j
  %t13 = icmp sle i64 %t14, 3
  br i1 %t13, label %b1, label %b6
b5:
  %t18 = load i32, ptr %k
  %t19 = trunc i32 %t18 to i8
  %t20 = add i8 %t19, 0
  %t21 = zext i8 %t20 to i32
  store i32 %t21, ptr %k
  call void @use()
  %t23 = load i64, ptr %j
  %t22 = icmp ult i64 %t23, 255
  br i1 %t22, label %b6, label %b6
b6:
  ret void
}
define void @f297(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %a, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 255
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i64 254, ptr %i
  %m0 = alloca i64
  store i64 1, ptr %m0
  %m1 = alloca i8
  store i8 -1, ptr %m1
  br label %b0
b0:
  %t5 = load i64, ptr %i
  %t6 = add i64 %t5, 255
  store i64 %t6, ptr %i
  %t8 = sext i32 %b to i64
  %t9 = trunc i64 %t8 to i8
  %t10 = zext i8 %t9 to i64
  %t7 = icmp sgt i64 %t10, 0
  br i1 %t7, label %b2, label %b2
b1:
  %t16 = load i64, ptr %i
  call void @use()
  store i64 1, ptr %i
  %t18 = load i64, ptr %i
  %t19 = trunc i64 %t18 to i32
  %t17 = icmp sgt i32 %t19, 2
  br i1 %t17, label %b3, label %b3
b2:
  call void @use()
  %t12 = load i64, ptr %i
  %t13 = trunc i64 %t12 to i16
  %t14 = zext i16 %t13 to i32
  %t15 = trunc i32 %t14 to i8
  %t11 = icmp sgt i8 %t15, 2
  br i1 %t11, label %b3, label %b3
b3:
  ret void
}
define void @f298(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %j = alloca i64
  %s0 = alloca i8
  %t1 = add i32 %a, 127
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i32
  %t3 = add i32 %b, 1
  store i32 %t3, ptr %s1
  %s2 = alloca i16
  %t4 = add i32 %b, 256
  %t5 = trunc i32 %t4 to i16
  store i16 %t5, ptr %s2
  store i32 255, ptr %i
  store i64 254, ptr %j
  %m0 = alloca i16
  store i16 256, ptr %m0
  %m1 = alloca i16
  store i16 257, ptr %m1
  br label %b0
b0:
  %t6 = icmp sge i32 %b, 1
  br i1 %t6, label %b2, label %b2
b1:
  br label %b2
b2:
  store i64 0, ptr %j
  %t7 = icmp sge i32 %b, 1
  br i1 %t7, label %b3, label %b3
b3:
  ret void
}
define internal void @g299(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i32
  %s0 = alloca i8
  %t1 = add i32 %b, 1
  %t2 = trunc i32 %t1 to i8
  store i8 %t2, ptr %s0
  %s1 = alloca i8
  %t3 = add i32 %a, 1
  %t4 = trunc i32 %t3 to i8
  store i8 %t4, ptr %s1
  store i32 254, ptr %i
  %m0 = alloca i16
  store i16 255, ptr %m0
  br label %b0
b0:
  %t5 = load i32, ptr %i
  %t6 = add i32 %t5, 255
  store i32 %t6, ptr %i
  %t8 = load i32, ptr %i
  %t7 = icmp sge i32 %t8, 2
  br i1 %t7, label %b1, label %b1
b1:
  call void @use()
  %t10 = load i32, ptr %i
  %t11 = trunc i32 %t10 to i16
  %t12 = trunc i16 %t11 to i8
  %t13 = zext i8 %t12 to i64
  %t9 = icmp uge i64 %t13, 1
  br i1 %t9, label %b2, label %b2
b2:
  call void @use()
  %t14 = load i32, ptr %i
  ret void
}
define void @f299(i32 %a, i32 %b) {
entry:
  %a.addr = alloca i32
  store i32 %a, ptr %a.addr
  %i = alloca i64
  %j = alloca i64
  %s0 = alloca i16
  %t1 = add i32 %b, 255
  %t2 = trunc i32 %t1 to i16
  store i16 %t2, ptr %s0
  store i64 1, ptr %i
  store i64 256, ptr %j
  %m0 = alloca i32
  store i32 256, ptr %m0
  br label %b0
b0:
  %t3 = load i64, ptr %i
  %t4 = add i64 %t3, 256
  store i64 %t4, ptr %i
  %t5 = load i64, ptr %j
  %t6 = trunc i64 %t5 to i8
  %t7 = add i8 %t6, 1
  %t8 = zext i8 %t7 to i64
  store i64 %t8, ptr %j
  store i64 2, ptr %j
  %t10 = call i32 @input()
  %t9 = icmp slt i32 %t10, 2
  br i1 %t9, label %b2, label %b1
b1:
  %t12 = load i64, ptr %i
  %t13 = trunc i64 %t12 to i8
  %t14 = sext i8 %t13 to i16
  %t15 = load i32, ptr %m0
  %t16 = trunc i32 %t15 to i16
  %t11 = icmp ule i16 %t14, %t16
  br i1 %t11, label %b1, label %b1
b2:
  call void @use()
  ret void
}
