# Offline drawing fixture only. RCX -> [W,H,X,Y,resultX,resultY]
.intel_syntax noprefix
.text
.global draw
draw:
 push r14
 push rbx
 sub rsp, 0x118
 vmovups [rsp], xmm6
 vmovups [rsp+16], xmm7
 vmovups [rsp+32], xmm8
 lea rbx, [rsp-0x190]
 vxorps xmm2,xmm2,xmm2
 vmovsd xmm0, [rcx]
 vmovsd [rsp+0xe0], xmm0
 vmovss xmm7, [rcx+8]
 vmovss xmm6, [rcx+12]
 vcvtss2sd xmm8, xmm2, [rsp+0xe0]
 lea r14,[rsp+0xe0]
 vcvtss2sd xmm0,xmm2,[r14+4]
 vmulsd xmm1,xmm8,[rip+nine]
 vmulsd xmm0,xmm0,[rip+sixteen]
 vdivsd xmm0,xmm1,xmm0
 vcvtsd2ss xmm0,xmm0,xmm0
 vmulss xmm0,xmm7,xmm0
 vmovsd xmm1,[rbx+0x1d0]
 vmovss [rcx+16],xmm0
 vmovss [rcx+20],xmm6
 vmovups xmm6,[rsp]
 vmovups xmm7,[rsp+16]
 vmovups xmm8,[rsp+32]
 add rsp,0x118
 pop rbx
 pop r14
 ret
# DD2VR scan::One requires at least 1 MiB of code
.space 1048576,0x90
.section .rdata,"dr"
.align 8
nine: .double 9.0
sixteen: .double 16.0
