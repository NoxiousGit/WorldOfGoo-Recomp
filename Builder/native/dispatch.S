#include "count.inc"
.text
.global appleDictionary
.hidden appleDictionary
appleDictionary:
  mov x3,sp
  b makeDictionary
.global applePrintf
.hidden applePrintf
applePrintf:
  mov x1,sp
  b appleVprintf
.global appleLog
.hidden appleLog
appleLog:
  mov x1,sp
  b logCF
// Apple ARM64 unnamed arguments begin at the incoming SP.
.global appleSnprintf
.hidden appleSnprintf
appleSnprintf:
  mov x3,sp
  b formatBuffer
.global appleInitFormat
.hidden appleInitFormat
appleInitFormat:
  mov x3,sp
  b formatObject
.balign 4
.global traps
.hidden traps
traps:
.set idx,0
.rept NIMPORTS
  mov w0,#idx
  mov x1,x30
  b missing
  .set idx,idx+1
.endr

// Resolve an IMP without losing integer, HFA, indirect-return or stack arguments.
.global sendMessage
.hidden sendMessage
sendMessage:
  sub sp,sp,#224
  stp x0,x1,[sp,#0]
  stp x2,x3,[sp,#16]
  stp x4,x5,[sp,#32]
  stp x6,x7,[sp,#48]
  stp x8,x30,[sp,#64]
  stp q0,q1,[sp,#80]
  stp q2,q3,[sp,#112]
  stp q4,q5,[sp,#144]
  stp q6,q7,[sp,#176]
  mov x2,x30
  bl lookup
  mov x16,x0
  ldp x0,x1,[sp,#0]
  ldp x2,x3,[sp,#16]
  ldp x4,x5,[sp,#32]
  ldp x6,x7,[sp,#48]
  ldp x8,x30,[sp,#64]
  ldp q0,q1,[sp,#80]
  ldp q2,q3,[sp,#112]
  ldp q4,q5,[sp,#144]
  ldp q6,q7,[sp,#176]
  add sp,sp,#224
  br x16

