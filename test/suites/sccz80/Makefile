include ../make.config



CFLAGS +=  -DNO_LOG_RUNNING -DNO_LOG_PASSED
# bool.c includes this tree's stdbool.h. zcc -isystem is the installed tree.
# A blanket -I pulls classic stdlib.h ahead of newlib, and +rc2014 -clib=new
# then calls exit_fastcall, which that library does not provide.
test_bool.bin: CFLAGS += -I../../../include

# --opt-code-speed is an sccz80-only knob; 80cc (and other compilers) reject it.
OPT_CODE_SPEED := $(if $(filter sccz80,$(COMPILER)),-Cc--opt-code-speed=all)

TARGET_Z80N = test_z80n_rshift.bin test_z80n_lshift.bin test_z80n_selfstruct.bin test_z80n_bytefast.bin
TARGET_8080 = test_8080_bitfields.bin test_8080_rshift.bin test_8080_lshift.bin test_8080_compare.bin test_8080_compare0.bin test_8080_compare_const.bin test_8080_compare_const2.bin test_8080_compare_const3.bin test_8080_compare_mconst.bin test_8080_compare_castconst.bin test_8080_signcmp.bin test_8080_ptrinc.bin test_8080_mult.bin test_8080_division.bin test_8080_bitwise.bin test_8080_selfstruct.bin test_8080_decrement.bin test_8080_switch64.bin test_8080_switchbyte.bin test_8080_castadd.bin test_8080_shiftxor.bin test_8080_callee2.bin test_8080_constlit.bin test_8080_castnest.bin test_8080_divzero.bin test_8080_conv.bin test_8080_fastcall_callee.bin test_8080_widen_llong.bin test_8080_bytefast.bin
TARGET_8085 = test_8085_bitfields.bin test_8085_rshift.bin test_8085_lshift.bin test_8085_compare.bin test_8085_compare0.bin test_8085_compare_const.bin test_8085_compare_const2.bin test_8085_compare_const3.bin test_8085_compare_mconst.bin test_8085_compare_castconst.bin test_8085_signcmp.bin test_8085_ptrinc.bin test_8085_mult.bin test_8085_division.bin test_8085_bitwise.bin test_8085_selfstruct.bin test_8085_decrement.bin test_8085_switch64.bin test_8085_switchbyte.bin test_8085_castadd.bin test_8085_shiftxor.bin test_8085_callee2.bin test_8085_constlit.bin test_8085_castnest.bin test_8085_divzero.bin test_8085_conv.bin test_8085_fastcall_callee.bin test_8085_widen_llong.bin test_8085_bytefast.bin
# longinit.c is the 8085 LDSI offset lock. The z80 wildcard runs it on
# sccz80 and 80cc. The extra 8085 binary is sccz80: the guard is in the
# sccz80 copt rules.
ifeq ($(COMPILER),sccz80)
TARGET_8085 += test_8085_longinit.bin
endif
TARGET_VM1 = test_vm1_bitfields.bin test_vm1_rshift.bin test_vm1_lshift.bin test_vm1_compare.bin test_vm1_compare0.bin test_vm1_compare_const.bin test_vm1_compare_const2.bin test_vm1_compare_const3.bin test_vm1_compare_mconst.bin test_vm1_compare_castconst.bin test_vm1_signcmp.bin test_vm1_ptrinc.bin test_vm1_mult.bin test_vm1_division.bin test_vm1_bitwise.bin test_vm1_selfstruct.bin test_vm1_decrement.bin test_vm1_switch64.bin test_vm1_callee2.bin test_vm1_constlit.bin test_vm1_castnest.bin test_vm1_divzero.bin test_vm1_conv.bin test_vm1_fastcall_callee.bin test_vm1_widen_llong.bin test_vm1_bytefast.bin
TARGET_GBZ80 = test_gbz80_rshift.bin test_gbz80_lshift.bin test_gbz80_compare.bin test_gbz80_compare0.bin test_gbz80_compare_const.bin test_gbz80_compare_const2.bin test_gbz80_compare_const3.bin test_gbz80_compare_mconst.bin test_gbz80_compare_castconst.bin test_gbz80_signcmp.bin test_gbz80_ptrinc.bin test_gbz80_mult.bin test_gbz80_division.bin test_gbz80_bitfields.bin test_gbz80_bitwise.bin test_gbz80_uminus.bin test_gbz80_loops.bin test_gbz80_selfstruct.bin test_gbz80_decrement.bin test_gbz80_switch64.bin test_gbz80_switchbyte.bin test_gbz80_castadd.bin test_gbz80_shiftxor.bin test_gbz80_callee2.bin test_gbz80_constlit.bin test_gbz80_castnest.bin test_gbz80_divzero.bin test_gbz80_conv.bin test_gbz80_fastcall_callee.bin test_gbz80_widen_llong.bin test_gbz80_bytefast.bin
# enumfixed.c is a fixed underlying type. The = lines above replace an earlier +=.
ifeq ($(COMPILER),sccz80)
TARGET_8080 += test_8080_enumfixed.bin
TARGET_8085 += test_8085_enumfixed.bin
TARGET_VM1 += test_vm1_enumfixed.bin
TARGET_GBZ80 += test_gbz80_enumfixed.bin
endif
# wideoff.c adds a long or a long long to a near or far pointer.
# 80cc does not widen a far pointer to long long. The z80 wildcard
# runs the same file.
ifeq ($(COMPILER),sccz80)
TARGET_8080 += test_8080_wideoff.bin
TARGET_8085 += test_8085_wideoff.bin
TARGET_GBZ80 += test_gbz80_wideoff.bin
endif
TARGET_R2KA = test_r2ka_bitfields.bin test_r2ka_rshift.bin test_r2ka_lshift.bin test_r2ka_compare.bin test_r2ka_compare0.bin test_r2ka_compare_const.bin test_r2ka_compare_const2.bin test_r2ka_compare_const3.bin test_r2ka_compare_mconst.bin test_r2ka_compare_castconst.bin test_r2ka_mult.bin test_r2ka_division.bin test_r2ka_bitwise.bin test_r2ka_selfstruct.bin test_r2ka_bytefast.bin
TARGET_R4K = test_r4k_bitfields.bin test_r4k_rshift.bin test_r4k_lshift.bin test_r4k_compare.bin test_r4k_compare0.bin test_r4k_compare_const.bin test_r4k_compare_const2.bin test_r4k_compare_const3.bin test_r4k_compare_mconst.bin test_r4k_compare_castconst.bin test_r4k_mult.bin test_r4k_division.bin test_r4k_bitwise.bin test_r4k_selfstruct.bin test_r4k_bytefast.bin
TARGET_R6K = test_r6k_bitfields.bin test_r6k_rshift.bin test_r6k_lshift.bin test_r6k_compare.bin test_r6k_compare0.bin test_r6k_compare_const.bin test_r6k_compare_const2.bin test_r6k_compare_const3.bin test_r6k_compare_mconst.bin test_r6k_compare_castconst.bin test_r6k_mult.bin test_r6k_division.bin test_r6k_bitwise.bin test_r6k_selfstruct.bin test_r6k_bytefast.bin
TARGET_RC2014 = test_rc2014_rshift_CODE.bin test_rc2014_lshift_CODE.bin test_rc2014_compare_CODE.bin test_rc2014_compare0_CODE.bin test_rc2014_compare_const_CODE.bin test_rc2014_compare_const2_CODE.bin test_rc2014_compare_const3_CODE.bin test_rc2014_compare_mconst_CODE.bin test_rc2014_compare_castconst_CODE.bin test_rc2014_mult_CODE.bin test_rc2014_division_CODE.bin test_rc2014_bitfields_CODE.bin test_rc2014_bitwise_CODE.bin test_rc2014_uminus_CODE.bin test_rc2014_loops_CODE.bin test_rc2014_selfstruct_CODE.bin
TARGET_KC160 = test_kc160_bitfields.bin test_kc160_rshift.bin test_kc160_lshift.bin test_kc160_compare.bin test_kc160_compare0.bin test_kc160_compare_const.bin test_kc160_compare_const2.bin test_kc160_compare_const3.bin test_kc160_compare_mconst.bin test_kc160_compare_castconst.bin test_kc160_mult.bin test_kc160_division.bin test_kc160_bitwise.bin test_kc160_selfstruct.bin test_kc160_bytefast.bin

# intmax format macros: 8-byte SCN*MAX and a PRIdMAX that prints a long-range value
TARGET_8080 += test_8080_intmaxfmt.bin
TARGET_8085 += test_8085_intmaxfmt.bin
TARGET_VM1 += test_vm1_intmaxfmt.bin
TARGET_GBZ80 += test_gbz80_intmaxfmt.bin

# ptrrow.c: a difference of rows is a signed element count. 8080, 8085
# and gbz80 use the same divide as the z80 run.
TARGET_8080 += test_8080_ptrrow.bin
TARGET_8085 += test_8085_ptrrow.bin
TARGET_GBZ80 += test_gbz80_ptrrow.bin

# constptr.c: a negative constant pointer step is a signed scale. The
# folded address is the same word on 8080, 8085 and gbz80.
TARGET_8080 += test_8080_constptr.bin
TARGET_8085 += test_8085_constptr.bin
TARGET_GBZ80 += test_gbz80_constptr.bin

# longaddk.c: a 32-bit add of a constant whose high half contains a 0
# byte. ld a,0 must keep the carry. 8080, 8085, gbz80 and vm1 add that
# half through A. The z80 wildcard runs the same file.
TARGET_8080 += test_8080_longaddk.bin
TARGET_8085 += test_8085_longaddk.bin
TARGET_VM1 += test_vm1_longaddk.bin
TARGET_GBZ80 += test_gbz80_longaddk.bin

# longadd0.c: adding a folded long 0 must keep the other long's halves
# in order. The same peephole runs on 8080, 8085, gbz80 and vm1.
# The z80 wildcard runs the same file.
TARGET_8080 += test_8080_longadd0.bin
TARGET_8085 += test_8085_longadd0.bin
TARGET_VM1 += test_vm1_longadd0.bin
TARGET_GBZ80 += test_gbz80_longadd0.bin

# shiftmask.c: a constant left of << whose count is a long masked by
# a small constant. The mask must not be pushed as the shifted value.
# The z80 wildcard runs the same file.
TARGET_8080 += test_8080_shiftmask.bin
TARGET_8085 += test_8085_shiftmask.bin
TARGET_VM1 += test_vm1_shiftmask.bin
TARGET_GBZ80 += test_gbz80_shiftmask.bin

# longgt80.c: INT_MIN > -1 is false. The Z80 helper's Z flag was set
# when the difference's high byte was 0x80. The z80 wildcard runs it.
TARGET_8080 += test_8080_longgt80.bin
TARGET_8085 += test_8085_longgt80.bin

# ptrcmp64.c: a pointer constant compared with a 64-bit value pushes
# the pointer, not the right-hand constant. The z80 wildcard runs it.
TARGET_8080 += test_8080_ptrcmp64.bin
TARGET_8085 += test_8085_ptrcmp64.bin

# shiftsat.c: a variable 32-bit shift by 32 or more saturates.
# Left and logical right become 0. Arithmetic right sign-fills.
# The z80 wildcard runs the same file. 8080, 8085, vm1 and gbz80
# are already listed. r2ka, r4k and r6k are not on that wildcard.
TARGET_8080 += test_8080_shiftsat.bin
TARGET_8085 += test_8085_shiftsat.bin
TARGET_VM1 += test_vm1_shiftsat.bin
TARGET_GBZ80 += test_gbz80_shiftsat.bin
TARGET_R2KA += test_r2ka_shiftsat.bin
TARGET_R4K += test_r4k_shiftsat.bin
TARGET_R6K += test_r6k_shiftsat.bin


CFILES = $(wildcard *.c)
# scalelock.c is the scale_stacked_offset listing. It has no main.
CFILES := $(filter-out scalelock.c,$(CFILES))
# condcarry.c is a comparison in an arm of ?:, and arms of different types. segments.c is the section of a
# constant, and the data of a function in the section of its code. floattruth.c is a float as a condition.
# sccz80 and 80cc run them, linked -lm.
ifeq ($(filter $(COMPILER),sccz80 80cc),)
CFILES := $(filter-out condcarry.c segments.c floattruth.c,$(CFILES))
else
TARGET_8080 += test_8080_condcarry.bin test_8080_segments.bin test_8080_floattruth.bin
TARGET_8085 += test_8085_condcarry.bin test_8085_segments.bin test_8085_floattruth.bin
TARGET_VM1 += test_vm1_condcarry.bin test_vm1_segments.bin test_vm1_floattruth.bin
TARGET_GBZ80 += test_gbz80_condcarry.bin test_gbz80_segments.bin test_gbz80_floattruth.bin
TARGET_Z80N += test_z80n_condcarry.bin test_z80n_segments.bin test_z80n_floattruth.bin
TARGET_R2KA += test_r2ka_condcarry.bin test_r2ka_segments.bin test_r2ka_floattruth.bin
TARGET_R4K += test_r4k_condcarry.bin test_r4k_segments.bin test_r4k_floattruth.bin
TARGET_R6K += test_r6k_condcarry.bin test_r6k_segments.bin test_r6k_floattruth.bin
TARGET_KC160 += test_kc160_condcarry.bin test_kc160_segments.bin test_kc160_floattruth.bin
endif
# banked.c is __banked objects and __far pointers: only the CPUs with the far routines run it. farptr.c is
# __far pointers kept in near memory. bitvalue.c is the value of an assignment to a bit-field. sccz80 and 80cc.
ifeq ($(filter $(COMPILER),sccz80 80cc),)
CFILES := $(filter-out banked.c farptr.c bitvalue.c,$(CFILES))
else
TARGET_8080 += test_8080_farptr.bin test_8080_bitvalue.bin
TARGET_8085 += test_8085_farptr.bin test_8085_bitvalue.bin
TARGET_VM1 += test_vm1_farptr.bin test_vm1_bitvalue.bin
TARGET_GBZ80 += test_gbz80_farptr.bin test_gbz80_bitvalue.bin
TARGET_Z80N += test_z80n_farptr.bin test_z80n_bitvalue.bin test_z80n_banked.bin
TARGET_R2KA += test_r2ka_farptr.bin test_r2ka_bitvalue.bin test_r2ka_banked.bin
TARGET_R4K += test_r4k_farptr.bin test_r4k_bitvalue.bin test_r4k_banked.bin
TARGET_R6K += test_r6k_farptr.bin test_r6k_bitvalue.bin test_r6k_banked.bin
TARGET_KC160 += test_kc160_farptr.bin test_kc160_bitvalue.bin
endif
# constpush.c is the #321 fold suite. sccz80 and 80cc run it.
# conv.c is the same compilers: char promotion, far compare, pointer
# difference, and the long-constant add. sdcc rejects __far here, and
# multi is not this suite. switchinit.c runs under every compiler.
ifeq ($(filter $(COMPILER),sccz80 80cc),)
CFILES := $(filter-out constpush.c conv.c,$(CFILES))
endif
# stdbit_ull.c needs the 64-bit forms, which sccz80 and 80cc have on the Z80 family (sdcc takes a 64-bit argument on the
# stack in newlib only).
ifeq ($(filter $(COMPILER),sccz80 80cc),)
CFILES := $(filter-out stdbit_ull.c,$(CFILES))
endif
# stdbit.c uses <stdbit.h>, which sccz80, sdcc and 80cc provide.
ifeq ($(filter $(COMPILER),sccz80 sdcc 80cc),)
CFILES := $(filter-out stdbit.c,$(CFILES))
endif
# nullptr.c is the C23 constant. sdcc's nullptr_t rejects == 0, ! and &&.
ifeq ($(filter $(COMPILER),sccz80 80cc),)
CFILES := $(filter-out nullptr.c,$(CFILES))
endif
# generic.c is C11 _Generic plus the C2y type-name operand. sccz80 and 80cc both run it.
ifeq ($(filter $(COMPILER),sccz80 80cc),)
CFILES := $(filter-out generic.c,$(CFILES))
endif
# typeof.c is the typeof specifier. sdcc in this tree does not take it.
ifeq ($(filter $(COMPILER),sccz80 80cc),)
CFILES := $(filter-out typeof.c,$(CFILES))
endif
# calllimit.c is expected to fail. It is checked separately, not run.
# parambad.c is the parameter-scope diagnostics. It is checked separately, not run.
# tagouter.c, taglist.c and tagkr.c reject a parameter tag defined again.
# tagnest.c is a nested bare forward of that tag. The new tag is incomplete.
# They are checked separately, not run.
# vla_*.c are variable-length and variably modified types. Each one aborts.
# badbound_*.c are array bounds that are not an integer constant expression,
# or that are negative. Each one aborts.
# novla_if.c and novla_80cc.c observe __STDC_NO_VLA__. They are not run.
# arrcast*.c are the incomplete-array cast diagnostics. They are not run.
# declbad.c is expected to fail. It is checked separately, not run.
# constmod.c assigns to const objects. It is checked separately, not run.
# cvrbad.c is rejected parameter-array syntax. It is checked separately, not run.
# cvrkr.c is K&R bracket qualifiers. sccz80 and 80cc both run it.
# parendecl.c is parentheses around a name. sccz80 and 80cc both run it.
# ptrvolatile.c locks the comment for volatile after *. It has no main.
# generic_bad.c is expected to fail. It is checked separately, not run.
# typeof_bad.c is expected to fail. It is checked separately, not run.
# inline_obj.c diagnoses inline on a non-function. It is not run.
# declskip_*.c each fail with one diagnostic. They are not run.
# callargs.c fills the argument table. sccz80 and 80cc both run it.
# declspec.c is issue #2335. sccz80 and 80cc both run it.
# static_kr.c is implicit-int K&R. sccz80 and 80cc both run it.
# selfstruct.c stays in CFILES, so the default z80 target runs it too.
# critical_isr.c is an asm lock. It has no main.
# critical_leave_asm.c and critical_leave_isr.c are asm locks.
# critical_into.c is expected to fail.
# labeldup.c defines one label twice. It is checked separately, not run.
# constmem.c stores through a const aggregate member. It is checked separately, not run.
# constmem2.c is a const member, and reseating a pointer member.
# funcblock.c is an inner static named __func__. Local statics are function-scoped.
# funcforge.c is a file-scope object with the derived __func__ name.
# funcshapes.c is a nested block and a different function. sccz80 only.
# funcafter.c is file-scope sizeof(__func__) after a function.
# funcinit.c is an initialiser use of __func__. Initialisers do not see local statics.
# labelstmt.c is the labelled statement. sccz80 and 80cc both run it.
# namedbad.c is named break and continue diagnostics. It is checked separately, not run.
# namedloop.c is N3355. sccz80 and 80cc both run it. namedbad.c checks the sccz80 wording only.
# hexbad.c is a 0x prefix with no hex digit. It is checked separately, not run.
# typeof_ident.c locks typeof as an identifier and sizeof(typeof).
# 80cc is a separate front end, so the file stays on sccz80.
# paramsize.c is the parameter-scope bound. sccz80 and 80cc both run it.
# ncinitglob.c is the zero-then-store order, a global leaf and GNU ranges. sccz80 and 80cc
# both run it; the order is sccz80's, which 80cc matches.
# bracesptr.c is a braced pointer to a struct. sccz80 and 80cc both run it.
# bracesptr_local.c pins the function-static diagnostic. It is not run.
# funcsize.c is sizeof(__func__). sccz80 and 80cc both run it.
# funcname.c is the C99 __func__ array. sccz80 and 80cc both run it.
# longinit.c is a long runtime initialiser. sccz80 and 80cc both run it.
# The 8085 binary above is the LDSI offset lock, sccz80 only.
# enumfixed.c is a fixed underlying type. This suite runs it on sccz80.
# 80cc's fixed-enum lock is test/suites/long_ir/enumfixed.c.
# stdcorder.c is the indirect __stdc order, including the two-argument fastcall
# control. sccz80 and 80cc both run it.
# critical.c is the __critical return suite. sccz80 and 80cc both run it.
# critical_leave.c is the leave value suite. sccz80 and 80cc both run it.
# constmul.c is the Z80N constant-multiply listing lock. It has no main.
# constmul127.c is the Z80N loss case. * 127 stays call l_mult. It has no main.
# stdcorder_r2l.c is the -set-r2l-by-default lock. The wildcard would
# compile it without that switch.
# implconv_*.c locks an implicit declaration yielding to a later
# convention. The checks need the warning text and, for __smallc,
# -set-r2l-by-default.
CFILES := $(filter-out banked_bad.c redecl.c redecl_bad.c arrayinc.c c1ifdef.c externinit_bad.c calllimit.c declbad.c memberbad.c unaryplus_bad.c constmod.c cvrbad.c ptrvolatile.c generic_bad.c typeof_bad.c inline_obj.c declskip_str.c declskip_brace.c critical_isr.c critical_leave_asm.c critical_leave_isr.c critical_into.c labeldup.c namedbad.c hexbad.c hexedge.c desig_chain.c desig_mix.c desig_anon.c desig_arr.c desig_ubits.c bracesptr_local.c parambad.c tagouter.c taglist.c tagkr.c tagnest.c arrcast.c arrcast_lit.c arrcast_call.c arrcast_auto.c constmem.c constmem2.c enumobj.c enumobj_bad.c funcconst.c funcblock.c funcforge.c funcafter.c funcinit.c constmul.c constmul127.c compare_volatile.c casefloat.c sizeofarr.c sizeofinc.c sizeofstar_inc.c sizeofstar_paren.c sizeofstar_arr.c sizeofstar_pexpr.c ucnchar.c fnptrfast.c stdcorder_r2l.c implconv_stdc.c implconv_smallc.c implconv_callee.c implconv_fast.c implconv_omit.c implconv_conflict.c implconv_proto.c implconv_reproto.c implconv_ordinary.c implconv_faststrip.c implconv_leadfast.c implconv_leadcallee.c implconv_leadsdcc.c implconv_leadproto.c implconv_leadadopt.c implconv_extern.c implconv_leadagree.c implconv_leadquiet.c implconv_twloc.c implconv_retmis.c,$(CFILES))
CFILES := $(filter-out vla_local.c vla_param.c vla_ptr.c vla_star.c vla_static_star.c vla_static_n.c vla_sizeof.c vla_cast.c vla_typedef.c vla_typeof.c vla_multi.c vla_global.c vla_const.c vla_ptrparam.c vla_inner.c vla_generic.c novla_if.c novla_80cc.c badbound_float.c badbound_negative.c,$(CFILES))
# castdec.c links -lm. The generic recipe does not, so only the sccz80
# target below builds it.
# genfloat.c is the folded-float comparison. It is linked -lm, --math32,
# and --math16 --math32. vm1 has no math16 product.
CFILES := $(filter-out castdec.c genfloat.c,$(CFILES))
# farobj.c, farcall.c and farsplit.c use far and near as names, fnptrstar.c is the
# call through (*pp), and stdcorder.c is above. sccz80 and 80cc run them all.
ifeq ($(filter $(COMPILER),sccz80 80cc),)
CFILES := $(filter-out farobj.c farcall.c farsplit.c fnptrstar.c stdcorder.c,$(CFILES))
endif
ifneq ($(COMPILER),sccz80)
CFILES := $(filter-out typeof_ident.c novla.c enumfixed.c funcshapes.c wideoff.c,$(CFILES))
endif
# unaryplus.c is C90 unary +.
# unaryplus_bad.c diagnoses pointer, array and struct unary +.
# fnparam.c adjusts a function parameter to a pointer.
# labeltd.c is a label in the typedef namespace. 80cc refuses its `if:`, a keyword.
# knrstruct.c passes a K&R struct by value.
# longdouble.c accepts double long and folds (long double)1.5.
# tentarr.c completes a tentative array.
# implicit.c is an omitted type. 80cc refuses its `sizeof int` and `(far)n`.
# subcomm.c is 2[a].
# tagblock.c is a block-scope tag.
# braceelide.c is C90 brace elision, including a char array written as
# characters.
# widelit.c is a C90 wide literal. 80cc refuses its L'' and its casts to an array.
# t17_ptrarray.c is a braced wide string on an array of pointers.
# widelit_bad.c, widelit_autoptr.c, widelit_ptrarr.c, widelit_amp*.c and
# wide_braced_char_ptr_array.c are diagnostics. They are not programs.
# widelit_false_*.c are casts that do not convert the wide string.
CFILES := $(filter-out widelit_bad.c widelit_autoptr.c widelit_ptrarr.c widelit_amptr.c widelit_amplong.c widelit_ampuchar.c widelit_ampstruct.c widelit_ampc2.c widelit_ampint.c widelit_ampstruct_auto.c widelit_ampc2_auto.c widelit_ampint_auto.c wide_braced_char_ptr_array.c widelit_false_sizeof.c widelit_false_addptr.c widelit_false_cond.c widelit_false_comma.c widelit_false_sizeof_arr.c widelit_false_call.c,$(CFILES))
ifeq ($(COMPILER),80cc)
CFILES := $(filter-out labeltd.c implicit.c widelit.c,$(CFILES))
endif
# longdouble_*.c are rejected specifier combinations. They are not programs.
# tentarr_*.c check storage and a sizeof that stays incomplete.
CFILES := $(filter-out longdouble_uns.c longdouble_ll.c longdouble_sig.c longdouble_ord.c longdouble_bare.c tentarr_emit.c tentarr_static.c tentarr_sizeof.c,$(CFILES))
ifeq ($(filter $(COMPILER),sccz80 80cc),)
CFILES := $(filter-out labelstmt.c critical_leave.c,$(CFILES))
endif
# sdcc is another front end. It takes none of these: named loops, GNU ranges, the sccz80 initialiser
# order, prototype scope, the __func__ array, block typedef shadowing, a comparison of type int.
ifeq ($(COMPILER),sdcc)
CFILES := $(filter-out blocktypedef.c paramsize.c funcname.c generic.c genericcmp.c ncinitrange.c ncinitglob.c selfinit.c longinit.c namedloop.c declspec.c critical.c,$(CFILES))
endif
TARGET_Z80 := $(foreach test,$(CFILES:.c=),test_$(test).bin)

ifeq ($(COMPILER),xcc)
all: $(TARGET_Z80)
else
all: $(TARGET_Z80) $(TARGET_8080) $(TARGET_8085) $(TARGET_VM1) $(TARGET_GBZ80) $(TARGET_Z80N) $(TARGET_R2KA) $(TARGET_RC2014) $(TARGET_R4K) $(TARGET_R6K) $(TARGET_KC160)
endif

ifneq ($(filter $(COMPILER),sccz80 80cc),)
all: test_redecl test_banked_bad
endif

# One past the fixed argument table must be diagnosed, not stored.
# declbad.c must diagnose specifier errors and must not leak a block typedef.
ifeq ($(COMPILER),sccz80)
all: test_calllimit test_declbad test_constmod test_constmem test_constmem2 test_funcblock test_funcforge test_funcafter test_funcconst test_specbad test_funcinit test_cvrbad test_ptrvolatile test_generic_bad test_typeof_bad test_inline_obj test_inline_linkage test_static_kr_linkage test_impldecl test_declskip test_declspec_sfr test_critical_isr test_critical_asm test_critical_leave test_critical_leave_isr test_critical_into test_labeldup test_namedbad test_hexbad test_hexedge test_desigoverlap test_mulscale_opt.bin test_mulscale_codegen test_z80n_constmul test_bracesptr_local test_parambad test_tagredef test_arrcast test_vladeny test_novla_macro test_badbound test_switchbyte_asm test_castadd_asm test_shiftxor_asm test_castdec.bin test_casefloat test_sizeofinc test_arrayinc test_externinit_bad test_c1ifdef test_ucnchar test_fnptrfast test_stdcorder_r2l test_boolbad test_implconv test_range_warn test_compare_volatile_asm
all: test_unaryplus_bad test_longdouble_bad test_tentarr_extra test_widelit_bad test_widelit_autoptr test_widelit_ptrarr test_widelit_amptr test_wide_braced_char_ptr_array test_widelit_false test_memberbad
all: test_genfloat_lm.bin test_genfloat_math32.bin test_genfloat_math16.bin
all: test_8080_genfloat_lm.bin test_8080_genfloat_math32.bin test_8080_genfloat_math16.bin
all: test_8085_genfloat_lm.bin test_8085_genfloat_math32.bin test_8085_genfloat_math16.bin
all: test_gbz80_genfloat_lm.bin test_gbz80_genfloat_math32.bin test_gbz80_genfloat_math16.bin
all: test_vm1_genfloat_lm.bin test_vm1_genfloat_math32.bin
all: test_scalelock
endif
ifeq ($(COMPILER),80cc)
all: test_widelit_bad test_widelit_autoptr test_widelit_ptrarr test_widelit_amptr test_wide_braced_char_ptr_array test_widelit_false test_range_warn
all: test_labeldup test_constmod test_constmem test_constmem2 test_arrcast test_vladeny test_badbound test_enumobj test_declspec_sfr test_critical_isr test_funcafter test_funcconst test_specbad test_casefloat test_sizeofinc test_ucnchar test_desigoverlap
endif
ifeq ($(filter $(COMPILER),sccz80 80cc),$(COMPILER))
all: test_8080_critical_leave.bin test_8085_critical_leave.bin test_vm1_critical_leave.bin test_gbz80_critical_leave.bin test_r2ka_critical_leave.bin test_z80n_critical_leave.bin test_z180_critical_leave.bin test_ez80_z80_critical_leave.bin test_kc160_critical_leave.bin test_r800_critical_leave.bin test_r4k_critical_leave.bin test_r6k_critical_leave.bin
endif

# signed/unsigned _Bool, a width other than 1, and a string initialiser.
# A _Bool * and an unsigned char * are not compatible.
.PHONY: test_boolbad
test_boolbad:
	@set -e; \
	bad() { \
	  printf '%s\n' "$$2" > boolbad_tmp.c; \
	  if zcc +test -vn -c -compiler=sccz80 boolbad_tmp.c -o boolbad_tmp.o > boolbad_tmp.output 2>&1; then \
	    echo "accepted: $$1"; exit 1; \
	  fi; \
	  if ! grep -F "$$3" boolbad_tmp.output >/dev/null; then \
	    echo "missing diagnostic for $$1"; cat boolbad_tmp.output; exit 1; \
	  fi; \
	}; \
	bad signed 'signed _Bool b;' "_Bool cannot be combined with other type specifiers"; \
	bad unsigned 'unsigned _Bool b;' "_Bool cannot be combined with other type specifiers"; \
	bad width 'struct { _Bool b:2; } s;' "A _Bool bit-field must have width 1"; \
	bad string '_Bool b[] = "ab";' "Cannot initialise a _Bool array from a string"; \
	printf '%s\n' 'void f(void){unsigned char *u=0; _Bool *b; b=u;}' > boolbad_ptr.c; \
	zcc +test -vn -c -compiler=sccz80 boolbad_ptr.c -o boolbad_ptr.o > boolbad_ptr.output 2>&1; \
	grep -F "incompatible-pointer-types" boolbad_ptr.output >/dev/null; \
	rm -f boolbad_tmp.c boolbad_tmp.o boolbad_tmp.output boolbad_ptr.c boolbad_ptr.o boolbad_ptr.output

.PHONY: test_bracesptr_local
test_bracesptr_local: bracesptr_local.c
	-zcc +test -vn -c -compiler=sccz80 $< -o bracesptr_local.o > bracesptr_local.output 2>&1
	grep -F "Unknown symbol: s" bracesptr_local.output
	rm -f bracesptr_local.o bracesptr_local.output

# A stacked long long scale calls l_i64_push_under_int. gbz80 drops the
# old value with add sp,8. 8080, 8085 and z80 park HL with ex de,hl
# (XCHG or the native Z80 op) and raise SP with ld hl,nn / add hl,sp.
# 8085 addresses a dead DE slot with ld de,sp+n / ex de,hl. That site
# must not use the preserve sandwich (ex de,hl / ld de,sp+n / ex de,hl)
# and must not be spelled ld hl,sp+n: z80asm -m8085 expands that sugar
# to the sandwich (EB 38 nn EB). A far long store keeps the high word
# in DE, so the sandwich is required there. -O2 folds it with
# sccz80_rules.1 (ex de,hl / ld de,%1 / ex de,hl -> ld hl,%1); the
# bytes are the same. Z80, 8080 and vm1 never emit ld de,sp+n.
.PHONY: test_scalelock
test_scalelock: scalelock.c
	@set -e; \
	d=/tmp/scalelock-$$$$; \
	rm -rf "$$d"; mkdir "$$d"; \
	trap 'rm -rf "$$d"' EXIT; \
	body() { awk -v fn="._$$2" '$$0 == fn { p = 1; next } p && /^[.]_/ { exit } p { print }' "$$1"; }; \
	need() { if ! body "$$1" "$$2" | grep -q "$$3"; then echo "missing $$3 in $$2 ($$1)"; exit 1; fi; }; \
	forbid() { if body "$$1" "$$2" | grep -q "$$3"; then echo "unexpected $$3 in $$2 ($$1)"; exit 1; fi; }; \
	deadde() { \
	  if body "$$1" "$$2" | grep -A2 -E 'ex[[:space:]]+de,hl' | grep -q -E 'ld[[:space:]]+de,sp\+'; then \
	    echo "preserve sandwich in $$2 ($$1)"; exit 1; \
	  fi; \
	  if body "$$1" "$$2" | grep -q -E 'ld[[:space:]]+hl,sp\+'; then \
	    echo "ld hl,sp+ in dead-DE $$2 ($$1)"; exit 1; \
	  fi; \
	}; \
	for cpu in z80 8080 8085 gbz80 vm1; do \
	  clib=; \
	  if [ "$$cpu" != z80 ]; then clib="-clib=$$cpu"; fi; \
	  for opt in 0 2; do \
	    if ! zcc +test -vn -compiler=sccz80 $$clib -O$$opt -a scalelock.c -o "$$d/$$cpu-O$$opt.asm" 2>"$$d/err"; then \
	      cat "$$d/err"; exit 1; \
	    fi; \
	  done; \
	done; \
	for f in "$$d"/*-O*.asm; do \
	  need "$$f" near_ll 'call[[:space:]]\+l_i64_push_under_int'; \
	  need "$$f" near_s_ll 'call[[:space:]]\+l_i64_push_under_int'; \
	  forbid "$$f" near_ll 'ld[[:space:]]\+b,8'; \
	  forbid "$$f" near_s_ll 'ld[[:space:]]\+b,8'; \
	  forbid "$$f" near_c 'call[[:space:]]\+l_i64_push_under_int'; \
	  forbid "$$f" near_ll_right 'call[[:space:]]\+l_i64_push_under_int'; \
	  forbid "$$f" near_ll_k 'call[[:space:]]\+l_i64_push_under_int'; \
	  forbid "$$f" far_ll 'call[[:space:]]\+l_i64_push_under_int'; \
	  need "$$f" near_ll_k 'inc[[:space:]]\+hl'; \
	done; \
	for f in "$$d"/gbz80-O*.asm; do \
	  if grep -q 'ex[[:space:]]\+de,hl' "$$f"; then echo "gbz80 still has ex de,hl in $$f"; exit 1; fi; \
	  need "$$f" near_ll 'add[[:space:]]\+sp,8'; \
	  need "$$f" near_s_ll 'add[[:space:]]\+sp,8'; \
	  need "$$f" far_ll 'ld[[:space:]]\+hl,sp+4'; \
	  need "$$f" far_l 'ld[[:space:]]\+hl,sp+4'; \
	done; \
	for f in "$$d"/8080-O*.asm "$$d"/vm1-O*.asm "$$d"/z80-O*.asm; do \
	  need "$$f" near_ll 'ex[[:space:]]\+de,hl'; \
	  need "$$f" near_ll 'ld[[:space:]]\+hl,8'; \
	  need "$$f" near_ll 'add[[:space:]]\+hl,sp'; \
	  if grep -q 'ld[[:space:]]\+de,sp+' "$$f"; then echo "LDSI form in $$f"; exit 1; fi; \
	done; \
	for f in "$$d"/8085-O*.asm; do \
	  need "$$f" near_ll 'ex[[:space:]]\+de,hl'; \
	  need "$$f" near_ll 'ld[[:space:]]\+hl,8'; \
	  need "$$f" far_ll 'ld[[:space:]]\+de,sp+4'; \
	  need "$$f" far_ll 'ld[[:space:]]\+bc,de'; \
	  need "$$f" far_l 'ld[[:space:]]\+de,sp+4'; \
	  if ! body "$$f" far_l | grep -A3 -E 'ld[[:space:]]+bc,hl' | grep -q -E 'ld[[:space:]]+(hl|de),sp\+'; then \
	    echo "far long store does not keep DE in $$f"; exit 1; \
	  fi; \
	  if ! body "$$f" far_s_l | grep -A3 -E 'ld[[:space:]]+bc,hl' | grep -q -E 'ld[[:space:]]+(hl|de),sp\+'; then \
	    echo "far long store does not keep DE in $$f"; exit 1; \
	  fi; \
	  deadde "$$f" far_ll; \
	  deadde "$$f" near_ll; \
	  deadde "$$f" near_s_ll; \
	done

.PHONY: test_calllimit
test_calllimit: calllimit.c
	-zcc +test -vn -c -compiler=sccz80 $< -o calllimit.o > calllimit.output 2>&1
	grep -F "Too many arguments in a call, the limit is 98" calllimit.output
	rm -f calllimit.o calllimit.output

# A lone tentative array is one element. extern has no storage here.
# A complete array is not shrunk by a later []. A static array with no
# size is diagnosed. sizeof of an array that is still incomplete fails.
.PHONY: test_tentarr_extra
test_tentarr_extra: tentarr_emit.c tentarr_static.c tentarr_sizeof.c
	zcc +test -vn -a -compiler=sccz80 tentarr_emit.c -o tentarr_emit.asm > tentarr_emit.output 2>&1
	grep -E '^[[:space:]]*\._t[[:space:]]+defs[[:space:]]+2$$' tentarr_emit.asm
	grep -E '^[[:space:]]*\._row[[:space:]]+defs[[:space:]]+6$$' tentarr_emit.asm
	grep -E '^[[:space:]]*\._full[[:space:]]+defs[[:space:]]+6$$' tentarr_emit.asm
	grep -E '^[[:space:]]*\._e[[:space:]]+defs' tentarr_emit.asm && exit 1 || true
	-zcc +test -vn -c -compiler=sccz80 tentarr_static.c -o tentarr_static.o > tentarr_static.output 2>&1
	grep -F "Array size missing in 's'" tentarr_static.output
	test ! -e tentarr_static.o
	-zcc +test -vn -c -compiler=sccz80 tentarr_sizeof.c -o tentarr_sizeof.o > tentarr_sizeof.output 2>&1
	grep -F "sizeof of incomplete type" tentarr_sizeof.output
	rm -f tentarr_emit.asm tentarr_emit.output tentarr_static.o tentarr_static.output \
	      tentarr_sizeof.o tentarr_sizeof.output

# unsigned/signed long double and long long double are not long double.
# The extra word is taken as a name. double long long is long double
# plus a type specifier, which is an error and not a name.
.PHONY: test_longdouble_bad
test_longdouble_bad: longdouble_uns.c longdouble_ll.c longdouble_sig.c longdouble_ord.c
	-zcc +test -vn -c -compiler=sccz80 longdouble_uns.c -o longdouble_uns.o > longdouble_uns.output 2>&1
	grep -F "Missing token, expecting = got x" longdouble_uns.output
	-zcc +test -vn -c -compiler=sccz80 longdouble_ll.c -o longdouble_ll.o > longdouble_ll.output 2>&1
	grep -F "Missing token, expecting = got x" longdouble_ll.output
	-zcc +test -vn -c -compiler=sccz80 longdouble_sig.c -o longdouble_sig.o > longdouble_sig.output 2>&1
	grep -F "Missing token, expecting = got x" longdouble_sig.output
	-zcc +test -vn -c -compiler=sccz80 longdouble_ord.c -o longdouble_ord.o > longdouble_ord.output 2>&1
	grep -F "Type specifier cannot follow long double" longdouble_ord.output
	@set -e; \
	trap 'rm -f longdouble_bare.c longdouble_bare.asm longdouble_bare.output' EXIT; \
	bad() { \
	  printf '%s\n' "$$2" > longdouble_bare.c; \
	  if zcc +test -vn -a -compiler=sccz80 longdouble_bare.c -o longdouble_bare.asm > longdouble_bare.output 2>&1; then \
	    echo "accepted: $$1"; exit 1; \
	  fi; \
	  if ! grep -F "Type specifier cannot follow long double" longdouble_bare.output >/dev/null; then \
	    echo "missing diagnostic for $$1"; cat longdouble_bare.output; exit 1; \
	  fi; \
	  if [ -f longdouble_bare.asm ] && grep -E '^\._(long|double|int|short|char|float|signed|unsigned|_Bool|_Accum|_Float16|void|struct|union|enum)[[:space:]]+defs' longdouble_bare.asm >/dev/null; then \
	    echo "keyword became an object: $$1"; cat longdouble_bare.asm; exit 1; \
	  fi; \
	}; \
	bad ld_long 'long double long;'; \
	bad dl_long 'double long long;'; \
	bad ld_int 'long double int;'; \
	bad ld_double 'long double double;'; \
	bad ld_short 'long double short;'; \
	bad ld_char 'long double char;'; \
	bad ld_float 'long double float;'; \
	bad ld_signed 'long double signed;'; \
	bad ld_unsigned 'long double unsigned;'; \
	bad ld_bool 'long double _Bool;'; \
	bad dl_int 'double long int;'; \
	bad dl_double 'double long double;'; \
	bad dl_short 'double long short;'; \
	bad dl_char 'double long char;'; \
	bad dl_float 'double long float;'; \
	bad dl_signed 'double long signed;'; \
	bad dl_unsigned 'double long unsigned;'; \
	bad dl_bool 'double long _Bool;'; \
	bad ld_void 'long double void;'; \
	bad ld_struct 'long double struct;'; \
	bad dl_union 'double long union;'; \
	bad ld_enum 'long double enum;'; \
	bad ld_accum 'long double _Accum;'; \
	bad dl_f16 'double long _Float16;'; \
	bad ld_const_long 'long double const long;'; \
	bad trail 'long double long x;'; \
	rm -f longdouble_uns.o longdouble_ll.o longdouble_sig.o longdouble_ord.o \
	      longdouble_uns.output longdouble_ll.output longdouble_sig.output longdouble_ord.output \
	      longdouble_bare.c longdouble_bare.asm longdouble_bare.output

# -32768 and -128 are in range. 65535 and 255 stay in range.
.PHONY: test_range_warn
test_range_warn: range.c
	zcc +test -vn -c -I../../framework -compiler=$(COMPILER) range.c -o range_warn.o > range_warn.output 2>&1
	@if grep -F "out of range" range_warn.output; then \
	  echo "signed minimum warned"; exit 1; \
	fi
	rm -f range_warn.o range_warn.output

# Pointer, array, function, void and struct unary + are not arithmetic.
.PHONY: test_widelit_bad test_widelit_autoptr test_widelit_ptrarr test_widelit_amptr test_widelit_false
test_widelit_bad: widelit_bad.c
	-zcc +test -vn -c -compiler=$(COMPILER) $< -o widelit_bad.o > widelit_bad.output 2>&1
	grep -F "Cannot initialise an array from a wide string" widelit_bad.output
	rm -f widelit_bad.o widelit_bad.output
test_widelit_autoptr: widelit_autoptr.c
	-zcc +test -vn -c -compiler=$(COMPILER) $< -o widelit_autoptr.o > widelit_autoptr.output 2>&1
	grep -F "Cannot initialise a pointer from a wide string" widelit_autoptr.output
	rm -f widelit_autoptr.o widelit_autoptr.output
test_widelit_ptrarr: widelit_ptrarr.c
	-zcc +test -vn -c -compiler=$(COMPILER) $< -o widelit_ptrarr.o > widelit_ptrarr.output 2>&1
	grep -F "Cannot initialise an array from a wide string" widelit_ptrarr.output
	rm -f widelit_ptrarr.o widelit_ptrarr.output
test_widelit_amptr: widelit_amptr.c widelit_amplong.c widelit_ampuchar.c widelit_ampstruct.c widelit_ampc2.c widelit_ampint.c widelit_ampstruct_auto.c widelit_ampc2_auto.c widelit_ampint_auto.c
	@set -e; \
	for f in widelit_amptr widelit_amplong widelit_ampuchar widelit_ampstruct widelit_ampc2 widelit_ampint widelit_ampstruct_auto widelit_ampc2_auto widelit_ampint_auto; do \
	  if zcc +test -vn -c -compiler=$(COMPILER) $$f.c -o $$f.o > $$f.output 2>&1; then \
	    echo "accepted: $$f"; exit 1; \
	  fi; \
	  if ! grep -F "Cannot initialise a pointer from a wide string" $$f.output >/dev/null; then \
	    echo "missing diagnostic for $$f"; cat $$f.output; exit 1; \
	  fi; \
	  rm -f $$f.o $$f.output; \
	done

# A cast converts a wide string only when that string is the operand.
# In widelit_false_call it is an argument, for which 80cc only warns.
test_widelit_false: widelit_false_sizeof.c widelit_false_addptr.c widelit_false_cond.c widelit_false_comma.c widelit_false_sizeof_arr.c widelit_false_call.c
	@set -e; \
	for f in widelit_false_sizeof widelit_false_addptr widelit_false_cond widelit_false_comma widelit_false_sizeof_arr $(if $(filter 80cc,$(COMPILER)),,widelit_false_call); do \
	  if zcc +test -vn -c -compiler=$(COMPILER) $$f.c -o $$f.o > $$f.output 2>&1; then \
	    echo "accepted: $$f"; exit 1; \
	  fi; \
	  if ! grep -F "Cannot initialise a pointer from a wide string" $$f.output >/dev/null; then \
	    echo "missing diagnostic for $$f"; cat $$f.output; exit 1; \
	  fi; \
	  rm -f $$f.o $$f.output; \
	done

.PHONY: test_wide_braced_char_ptr_array
test_wide_braced_char_ptr_array: wide_braced_char_ptr_array.c
	-zcc +test -vn -c -compiler=$(COMPILER) $< -o wide_braced_char_ptr_array.o > wide_braced_char_ptr_array.output 2>&1
	grep -F "Cannot initialise a pointer from a wide string" wide_braced_char_ptr_array.output
	rm -f wide_braced_char_ptr_array.o wide_braced_char_ptr_array.output

.PHONY: test_unaryplus_bad
test_unaryplus_bad: unaryplus_bad.c
	-zcc +test -vn -c -compiler=sccz80 $< -o unaryplus_bad.o > unaryplus_bad.output 2>&1
	test `grep -c -F "Unary + operator is not valid for a non-arithmetic operand" unaryplus_bad.output` -eq 5
	rm -f unaryplus_bad.o unaryplus_bad.output

.PHONY: test_memberbad
test_memberbad: memberbad.c
	-zcc +test -vn -c -compiler=sccz80 $< -o memberbad.o > memberbad.output 2>&1
	grep -F "Missing token, expecting = got }" memberbad.output
	grep -F "Unknown member: 'm2'" memberbad.output
	rm -f memberbad.o memberbad.output

.PHONY: test_declbad
test_declbad: declbad.c
	-zcc +test -vn -c -compiler=sccz80 $< -o declbad.o > declbad.output 2>&1
	grep -F "Function modifier __preserves_regs must follow the declarator" declbad.output
	grep -F "More than one storage class in declaration" declbad.output
	grep -F "Storage class specifier is not permitted here" declbad.output
	grep -F "Missing token, expecting ( got l" declbad.output
	grep -F "Typedef 'Tval' is not a variable" declbad.output
	grep -F "Found K&R declaration" declbad.output && exit 1 || true
	rm -f declbad.o declbad.output

# Assignment to a const object, a const pointer, or a const pointee.
.PHONY: test_constmod
test_constmod: constmod.c
	-zcc +test -vn -c -compiler=$(COMPILER) $< -o constmod.o > constmod.output 2>&1
	grep -F "Attempt to modify const lvalue 'x'" constmod.output
	grep -F "Attempt to modify const lvalue 'w'" constmod.output
	grep -F "Attempt to modify const lvalue 'p'" constmod.output
	grep -F "Attempt to modify const lvalue 'g'" constmod.output
	test `grep -c -F "Attempt to modify const lvalue" constmod.output` -eq 7
	rm -f constmod.o constmod.output

# A const aggregate member is not assignable. A const member of a
# mutable aggregate is not either. Reseating the pointer member of a
# const aggregate is not. The mutable counterparts live in constagg.c.
.PHONY: test_constmem
test_constmem: constmem.c
	-zcc +test -vn -c -compiler=$(COMPILER) $< -o constmem.o > constmem.output 2>&1
	test `grep -c -F "Attempt to modify const lvalue" constmem.output` -eq 10
	grep -F "Attempt to modify const lvalue 's'" constmem.output
	rm -f constmem.o constmem.output

# The compiler stops at 10 errors, so these two stay in their own file.
# A const member is not assignable. A mutable member of that aggregate is.
# The pointer member of a const aggregate cannot be reseated.
.PHONY: test_constmem2
test_constmem2: constmem2.c
	-zcc +test -vn -c -compiler=$(COMPILER) $< -o constmem2.o > constmem2.output 2>&1
	test `grep -c -F "Attempt to modify const lvalue" constmem2.output` -eq 2
	rm -f constmem2.o constmem2.output

# An inner-block static named __func__ is the implicit array.
.PHONY: test_funcblock
test_funcblock: funcblock.c
	-zcc +test -vn -c -compiler=sccz80 $< -o funcblock.o > funcblock.output 2>&1
	grep -F "Symbol __func__ is already defined" funcblock.output
	rm -f funcblock.o funcblock.output

# A file-scope object with the derived name is not __func__.
.PHONY: test_funcforge
test_funcforge: funcforge.c
	@if zcc +test -vn -c -compiler=sccz80 $< -o funcforge.o > funcforge.output 2>&1; then \
	  echo "forged __func__ global was accepted"; cat funcforge.output; exit 1; \
	fi
	grep -F "Symbol __func__ is already defined" funcforge.output
	rm -f funcforge.o funcforge.output

# File-scope sizeof(__func__) does not use the previous function.
.PHONY: test_funcafter
test_funcafter: funcafter.c
	-zcc +test -vn -c -compiler=$(COMPILER) $< -o funcafter.o > funcafter.output 2>&1
	grep -F "Unknown symbol: __func__" funcafter.output
	rm -f funcafter.o funcafter.output

# An initialiser does not see __func__. Same lookup as any local static.
# __func__ is const: a store into it is an error.
.PHONY: test_funcconst
test_funcconst: funcconst.c
	-zcc +test -vn -c -compiler=$(COMPILER) $< -o funcconst.o > funcconst.output 2>&1
	grep -F "Attempt to modify const lvalue" funcconst.output
	rm -f funcconst.o funcconst.output

.PHONY: test_funcinit
test_funcinit: funcinit.c
	-zcc +test -vn -c -compiler=sccz80 $< -o funcinit.o > funcinit.output 2>&1
	grep -F "Unknown symbol: __func__" funcinit.output
	rm -f funcinit.o funcinit.output

# static and cvr-qualifiers belong on the outermost parameter array only.
.PHONY: test_cvrbad
test_cvrbad: cvrbad.c
	-zcc +test -vn -c -compiler=sccz80 $< -o cvrbad.o > cvrbad.output 2>&1
	test `grep -c -F "only permitted on the outermost array of a parameter" cvrbad.output` -eq 3
	grep -F "static in an array bound requires a constant size" cvrbad.output
	test `grep -c -F "Attempt to modify const lvalue 'b'" cvrbad.output` -eq 2
	grep -F "Attempt to modify const lvalue 'a'" cvrbad.output
	rm -f cvrbad.o cvrbad.output

# volatile after * is kept. const and volatile may stand in either order.
.PHONY: test_ptrvolatile
test_ptrvolatile: ptrvolatile.c
	zcc +test -vn -a -compiler=sccz80 ptrvolatile.c -o ptrvolatile.opt
	grep -F "int * volatile p" ptrvolatile.opt
	grep -F "int * const volatile q" ptrvolatile.opt
	grep -F "int * const volatile r" ptrvolatile.opt
	grep -F "volatile int * s" ptrvolatile.opt
	grep -F "int * const c" ptrvolatile.opt
	grep -F "const int * d" ptrvolatile.opt
	grep -F "int * const b" ptrvolatile.opt
	grep -F "int const * " ptrvolatile.opt && exit 1 || true
	rm -f ptrvolatile.opt
# A 0x prefix with no hex digit stays in the input. The error is on the 0,
# and the following semicolon is not discarded.
.PHONY: test_hexbad
test_hexbad: hexbad.c
	-zcc +test -vn -c -compiler=sccz80 $< -o hexbad.o > hexbad.output 2>&1
	grep -F ":1:9: error: Invalid expression" hexbad.output
	grep -F ":1:12: error: Expecting constant expression" hexbad.output
	grep -F ":2:9: error: Invalid expression" hexbad.output
	grep -F ":2:11: error: Expecting constant expression" hexbad.output
	grep -F ":1:11: error: Invalid expression" hexbad.output && exit 1 || true
	grep -F ":2:11: error: Invalid expression" hexbad.output && exit 1 || true
	grep -F "Unexpected end of file" hexbad.output && exit 1 || true
	rm -f hexbad.o hexbad.output

# Binade boundaries must round into the next exponent. A carry that stays
# in the mantissa turns 0x1.ffffffffff8p0 into the bytes of -1.
.PHONY: test_hexedge
test_hexedge: hexedge.c
	zcc +test -vn -S -compiler=sccz80 hexedge.c -o hexedge_z80.asm
	zcc +test -vn -S -compiler=sccz80 -Cc-fp-mode=ieee hexedge.c -o hexedge_ieee.asm
	zcc +test -vn -S -compiler=sccz80 -Cc-fp-mode=mbf32 hexedge.c -o hexedge_mbf32.asm
	zcc +test -vn -S -compiler=sccz80 -Cc-fp-mode=mbf64 hexedge.c -o hexedge_mbf64.asm
	grep -F "$$(printf 'defb\t0,0,0,0,0,130')" hexedge_z80.asm
	grep -F "$$(printf 'defb\t0,0,0,0,128,130')" hexedge_z80.asm
	grep -F "$$(printf 'defb\t0,0,0,0,64,132')" hexedge_z80.asm
	grep -F "$$(printf 'defb\t0,0,0,0,128,129')" hexedge_z80.asm && exit 1 || true
	grep -F "$$(printf 'defb\t0,0,0,64')" hexedge_ieee.asm
	grep -F "$$(printf 'defb\t0,0,0,59')" hexedge_ieee.asm
	grep -F "$$(printf 'defb\t0,0,64,65')" hexedge_ieee.asm
	grep -F "$$(printf 'defb\t0,0,0,130')" hexedge_mbf32.asm
	grep -F "$$(printf 'defb\t0,0,0,120')" hexedge_mbf32.asm
	grep -F "$$(printf 'defb\t0,0,64,132')" hexedge_mbf32.asm
	grep -F "$$(printf 'defb\t4,0,0,0,0,0,0,129')" hexedge_mbf64.asm
	grep -F "$$(printf 'defb\t0,0,0,0,0,0,64,132')" hexedge_mbf64.asm
	grep -F "$$(printf 'defb\t0,0,0,0,0,0,0,129')" hexedge_mbf64.asm && exit 1 || true
	rm -f hexedge_z80.asm hexedge_ieee.asm hexedge_mbf32.asm hexedge_mbf64.asm

	grep -F "Found K&R declaration" declbad.output && exit 1 || true
	rm -f declbad.o declbad.output

# The name is not visible inside its own bound.
.PHONY: test_parambad
test_parambad: parambad.c
	-zcc +test -vn -c -compiler=sccz80 $< -o parambad.o > parambad.output 2>&1
	grep -F "Unknown symbol: buf" parambad.output
	grep -F "Unknown symbol: n" parambad.output && exit 1 || true
	grep -F "variable length arrays" parambad.output && exit 1 || true
	rm -f parambad.o parambad.output

# A definition parameter tag owns the outermost body block.
# The same list, and a K&R declaration list, reject a second definition.
# A nested bare forward starts an incomplete tag.
.PHONY: test_tagredef
test_tagredef: tagouter.c taglist.c tagkr.c tagnest.c
	-zcc +test -vn -c -compiler=sccz80 tagouter.c -o tagouter.o > tagouter.output 2>&1
	grep -F "Symbol FD is already defined" tagouter.output
	-zcc +test -vn -c -compiler=sccz80 taglist.c -o taglist.o > taglist.output 2>&1
	grep -F "Symbol TP is already defined" taglist.output
	-zcc +test -vn -c -compiler=sccz80 tagkr.c -o tagkr.o > tagkr.output 2>&1
	grep -F "Symbol KR is already defined" tagkr.output
	-zcc +test -vn -c -compiler=sccz80 tagnest.c -o tagnest.o > tagnest.output 2>&1
	grep -F "incompletely defined struct 'KN'" tagnest.output
	rm -f tagouter.o tagouter.output taglist.o taglist.output tagkr.o tagkr.output tagnest.o tagnest.output

# Each shape is one fatal error. No object, and no one-byte recovery.
VLA_DENY_SRC = vla_local.c vla_param.c vla_ptr.c vla_star.c vla_static_star.c vla_static_n.c vla_sizeof.c vla_cast.c vla_typedef.c vla_typeof.c vla_multi.c vla_global.c vla_const.c vla_ptrparam.c vla_inner.c vla_generic.c
# [*] in a prototype is valid C23, and a const integer object is a constant expression in C2y (N3833).
# 80cc takes both; sccz80 does not.
VLA_DENY_RUN = $(if $(filter 80cc,$(COMPILER)),$(filter-out vla_star.c vla_static_star.c vla_const.c,$(VLA_DENY_SRC)),$(VLA_DENY_SRC))
.PHONY: test_vladeny
test_vladeny: $(VLA_DENY_RUN)
	@set -e; \
	for f in $(VLA_DENY_RUN); do \
	  base=$${f%.c}; \
	  rm -f $$base.o $$base.output; \
	  if zcc +test -vn -c -compiler=$(COMPILER) $$f -o $$base.o > $$base.output 2>&1; then \
	    echo "$$f compiled"; exit 1; \
	  fi; \
	  grep -F "variable length arrays and variably modified types are not supported" $$base.output; \
	  grep -F "Compilation aborted" $$base.output; \
	  if grep -F "Expecting constant expression" $$base.output; then exit 1; fi; \
	  if test -e $$base.o; then echo "$$f emitted an object"; exit 1; fi; \
	  rm -f $$base.o $$base.output; \
	done; \
	rm -f vla_local_direct.asm vla_local_direct.output; \
	if z88dk-$(COMPILER) -mz80 vla_local.c -o vla_local_direct.asm > vla_local_direct.output 2>&1; then \
	  echo "direct vla_local compiled"; exit 1; \
	fi; \
	grep -F "variable length arrays and variably modified types are not supported" vla_local_direct.output; \
	grep -F "Compilation aborted" vla_local_direct.output; \
	if test -e vla_local_direct.asm; then echo "direct vla_local emitted asm"; exit 1; fi; \
	rm -f vla_local_direct.asm vla_local_direct.output

# A floating or negative bound is not a variable length array. It is still
# an invalid bound, and it aborts with its own diagnostic. No object.
.PHONY: test_badbound
test_badbound: badbound_float.c badbound_negative.c
	@set -e; \
	rm -f badbound_float.o badbound_float.output; \
	if zcc +test -vn -c -compiler=$(COMPILER) badbound_float.c -o badbound_float.o > badbound_float.output 2>&1; then \
	  echo "badbound_float.c compiled"; exit 1; \
	fi; \
	grep -F "Array bound is not an integer constant expression" badbound_float.output; \
	grep -F "Compilation aborted" badbound_float.output; \
	if grep -F "variable length arrays" badbound_float.output; then exit 1; fi; \
	if test -e badbound_float.o; then echo "badbound_float.c emitted an object"; exit 1; fi; \
	rm -f badbound_float.o badbound_float.output; \
	rm -f badbound_negative.o badbound_negative.output; \
	if zcc +test -vn -c -compiler=$(COMPILER) badbound_negative.c -o badbound_negative.o > badbound_negative.output 2>&1; then \
	  echo "badbound_negative.c compiled"; exit 1; \
	fi; \
	grep -F "Negative Size Illegal" badbound_negative.output; \
	grep -F "Compilation aborted" badbound_negative.output; \
	if grep -F "variable length arrays" badbound_negative.output; then exit 1; fi; \
	if test -e badbound_negative.o; then echo "badbound_negative.c emitted an object"; exit 1; fi; \
	rm -f badbound_negative.o badbound_negative.output

# __STDC_NO_VLA__, _ATOMICS__, _COMPLEX__ and _THREADS__ are 1 for sccz80, zcc -compiler=$(COMPILER),
# -compiler=multi, zcc -compiler=80cc and a direct z88dk-80cc compile.
.PHONY: test_novla_macro
test_novla_macro: novla_if.c novla_80cc.c
	zcc +test -vn -E -compiler=$(COMPILER) novla_if.c -o novla_if.sccz80.i
	grep -F "novla_seen =  1" novla_if.sccz80.i
	zcc +test -vn -E -compiler=multi novla_if.c -o novla_if.multi.i
	grep -F "novla_seen =  1" novla_if.multi.i
	z88dk-$(COMPILER) -mz80 novla_if.c -o novla_if_direct.asm
	grep -F "._novla_seen" novla_if_direct.asm
	grep -E "defw[[:space:]]+1" novla_if_direct.asm
	zcc +test -vn -E -compiler=80cc novla_80cc.c -o novla_80cc.i
	grep -F "int novla_present;" novla_80cc.i
	z88dk-80cc -mz80 novla_80cc.c -o novla_80cc_direct.asm
	grep -F "_novla_present" novla_80cc_direct.asm
	rm -f novla_80cc_direct.asm novla_if.sccz80.i novla_if.multi.i novla_if_direct.asm novla_80cc.i novla_if.c.i novla_80cc.c.i

# An initialised enum object is writable data, not rodata, and a const enum object is const.
.PHONY: test_enumobj
test_enumobj: enumobj.c enumobj_bad.c
	zcc +test -vn -S -compiler=$(COMPILER) enumobj.c -o enumobj.asm
	awk '/SECTION/ { sec = $$2 } /^\._?(g_init|s_init|arr)/ { print sec, $$1 }' enumobj.asm > enumobj.sections
	grep -c . enumobj.sections | grep -qx 3
	grep -F rodata enumobj.sections && exit 1 || true
	awk '/SECTION/ { sec = $$2 } /^\._?c_init/ { print sec }' enumobj.asm | grep -F rodata
	-zcc +test -vn -c -compiler=$(COMPILER) enumobj_bad.c -o enumobj_bad.o > enumobj_bad.output 2>&1
	test `grep -c -F "Attempt to modify const lvalue" enumobj_bad.output` -eq 2
	rm -f enumobj.asm enumobj.sections enumobj_bad.o enumobj_bad.output

# A specifier given twice, or after a typedef name, is an error. sccz80 takes `int int`.
SPEC_BAD = "short short s;" "long long long l;" "unsigned unsigned u;" "short long s;" "typedef int word; word unsigned w;" $(if $(filter 80cc,$(COMPILER)),"int int i;")
.PHONY: test_specbad
test_specbad: specorder.c
	@set -e; for s in $(SPEC_BAD); do \
	  printf '%s\n' "$$s" > specbad_tmp.c; \
	  if zcc +test -vn -c -compiler=$(COMPILER) specbad_tmp.c -o specbad_tmp.o > /dev/null 2>&1; then \
	    echo "accepted: $$s"; rm -f specbad_tmp.c specbad_tmp.o; exit 1; \
	  fi; \
	done; \
	rm -f specbad_tmp.c specbad_tmp.o

# Four incomplete-array casts. A complete array and a compound literal stay out.
# 80cc takes a compound literal, so arrcast_lit.c compiles there and only the missing diagnostic is checked.
.PHONY: test_arrcast
test_arrcast: arrcast.c arrcast_lit.c arrcast_call.c arrcast_auto.c
	-zcc +test -vn -c -compiler=$(COMPILER) arrcast.c -o arrcast.o > arrcast.output 2>&1
	test `grep -c -F "Cast to incomplete array type" arrcast.output` -eq 9
	-zcc +test -vn -c -compiler=$(COMPILER) arrcast_lit.c -o arrcast_lit.o > arrcast_lit.output 2>&1
	$(if $(filter sccz80,$(COMPILER)),grep -F "Invalid expression" arrcast_lit.output)
	grep -F "Cast to incomplete array type" arrcast_lit.output && exit 1 || true
	-zcc +test -vn -c -compiler=$(COMPILER) arrcast_call.c -o arrcast_call.o > arrcast_call.output 2>&1
	test `grep -c -F "Cast to incomplete array type" arrcast_call.output` -eq 4
	-zcc +test -vn -c -compiler=$(COMPILER) arrcast_auto.c -o arrcast_auto.o > arrcast_auto.output 2>&1
	test `grep -c -F "Cast to incomplete array type" arrcast_auto.output` -eq 3
	rm -f arrcast.o arrcast_lit.o arrcast_call.o arrcast_auto.o arrcast.output arrcast_lit.output arrcast_call.output arrcast_auto.output
.PHONY: test_labeldup
.PHONY: test_ucnchar
test_ucnchar: ucnchar.c
	-zcc +test -vn -c -compiler=$(COMPILER) $< -o ucnchar.o > ucnchar.output 2>&1
	grep -F "does not fit a character constant" ucnchar.output
	rm -f ucnchar.o ucnchar.output

# A sized array of an incomplete struct is diagnosed. The dump must not
# emit defs -2. An unsized extern of that struct is not the same error.
# A complete int[2] is still stored, so the dump ran. zcc drops -o when
# sccz80 exits non-zero, so the kept .opt is the assembly.
.PHONY: test_arrayinc
test_arrayinc: arrayinc.c
	rm -rf arrayinc.tmp
	mkdir arrayinc.tmp
	-TMPDIR=$(CURDIR)/arrayinc.tmp zcc +test -vn -a -no-cleanup -compiler=sccz80 arrayinc.c -o arrayinc.asm > arrayinc.output 2>&1
	test `grep -c -F "Array element type is incomplete" arrayinc.output` -eq 1
	opt=$$(find arrayinc.tmp -name '*.opt' -print); \
	test -n "$$opt"; \
	grep -F "defs -2" $$opt && exit 1 || true; \
	grep -E '^[[:space:]]*\._c[[:space:]]+defs[[:space:]]+4$$' $$opt
	rm -rf arrayinc.tmp arrayinc.asm arrayinc.output

# A block-scope extern with '=' is diagnosed and not initialised.
# File-scope extern int x = 1 stays a definition (externinit.c).
.PHONY: test_externinit_bad
test_externinit_bad: externinit_bad.c
	-zcc +test -vn -c -compiler=sccz80 externinit_bad.c -o externinit_bad.o > externinit_bad.output 2>&1
	grep -F "A block-scope declaration with linkage cannot have an initialiser" externinit_bad.output
	rm -f externinit_bad.o externinit_bad.output

# Declarations of one object with different types are errors. Those that agree are not.
.PHONY: test_redecl
test_redecl: redecl.c redecl_bad.c
	-zcc +test -vn -c -compiler=$(COMPILER) redecl_bad.c -o redecl_bad.o > redecl_bad.output 2>&1
	for n in 1 2 3 4 5 6 7 8 9 10; do \
		grep -E "error: Declaration of 'n$$n': .* does not match declaration" redecl_bad.output || exit 1; \
	done
	test ! -f redecl_bad.o
	zcc +test -vn -c -compiler=$(COMPILER) redecl.c -o redecl.o > redecl.output 2>&1
	grep -F "does not match" redecl.output && exit 1 || true
	rm -f redecl_bad.output redecl.o redecl.output

# The address of a __banked variable is not a constant, but it can initialise a local.
.PHONY: test_banked_bad
test_banked_bad: banked_bad.c
	-zcc +test -vn -c -compiler=$(COMPILER) banked_bad.c -o banked_bad.o > banked_bad.output 2>&1
	test `grep -c "error: The address of .* is not a compile-time constant" banked_bad.output` -eq 4
	test `grep -c "error:" banked_bad.output` -eq 4
	test ! -f banked_bad.o
	rm -f banked_bad.output

# c1mode #ifdef uses the macro symbol, not the old text buffer.
.PHONY: test_c1ifdef
test_c1ifdef: c1ifdef.c
	z88dk-sccz80 --c1mode -mz80 -DYES c1ifdef.c -o c1ifdef.opt
	test `grep -c -E 'defw[[:space:]]+2$$' c1ifdef.opt` -eq 1
	test `grep -c -E 'defw[[:space:]]+3$$' c1ifdef.opt` -eq 1
	test `grep -c -E 'defw[[:space:]]+4$$' c1ifdef.opt` -eq 1
	grep -E 'defw[[:space:]]+[5-9]$$' c1ifdef.opt && exit 1 || true
	grep -F "_from_absent" c1ifdef.opt && exit 1 || true
	grep -F "_from_ndef" c1ifdef.opt && exit 1 || true
	rm -f c1ifdef.opt

.PHONY: test_sizeofinc
test_sizeofinc: sizeofarr.c sizeofinc.c sizeofstar_inc.c sizeofstar_paren.c sizeofstar_arr.c sizeofstar_pexpr.c
	-zcc +test -vn -c -compiler=$(COMPILER) sizeofarr.c -o sizeofarr.o > sizeofarr.output 2>&1
	grep -F "sizeof of incomplete type" sizeofarr.output
	-zcc +test -vn -c -compiler=$(COMPILER) sizeofinc.c -o sizeofinc.o > sizeofinc.output 2>&1
	grep -F "sizeof of incomplete type" sizeofinc.output
	-zcc +test -vn -c -compiler=$(COMPILER) sizeofstar_inc.c -o sizeofstar_inc.o > sizeofstar_inc.output 2>&1
	grep -F "sizeof of incomplete type" sizeofstar_inc.output
	-zcc +test -vn -c -compiler=$(COMPILER) sizeofstar_paren.c -o sizeofstar_paren.o > sizeofstar_paren.output 2>&1
	grep -F "sizeof of incomplete type" sizeofstar_paren.output
	-zcc +test -vn -c -compiler=$(COMPILER) sizeofstar_arr.c -o sizeofstar_arr.o > sizeofstar_arr.output 2>&1
	grep -F "sizeof of incomplete type" sizeofstar_arr.output
	-zcc +test -vn -c -compiler=$(COMPILER) sizeofstar_pexpr.c -o sizeofstar_pexpr.o > sizeofstar_pexpr.output 2>&1
	grep -F "sizeof of incomplete type" sizeofstar_pexpr.output
	rm -f sizeofarr.o sizeofarr.output sizeofinc.o sizeofinc.output sizeofstar_inc.o sizeofstar_inc.output sizeofstar_paren.o sizeofstar_paren.output sizeofstar_arr.o sizeofstar_arr.output sizeofstar_pexpr.o sizeofstar_pexpr.output

.PHONY: test_casefloat
test_casefloat: casefloat.c
	-zcc +test -vn -c -compiler=$(COMPILER) $< -o casefloat.o > casefloat.output 2>&1
	grep -F "Case label is not an integer constant" casefloat.output
	rm -f casefloat.o casefloat.output

test_labeldup: labeldup.c
	-zcc +test -vn -c -compiler=$(COMPILER) $< -o labeldup.o > labeldup.output 2>&1
	grep -F "Label 'twice' is already defined" labeldup.output
	grep -F "ir_validate" labeldup.output && exit 1 || true
	rm -f labeldup.o labeldup.output

# A name on if, a declaration, or a brace is not the loop. continue cannot name a switch.
.PHONY: test_namedbad
test_namedbad: namedbad.c
	-zcc +test -vn -c -compiler=sccz80 $< -o namedbad.o > namedbad.output 2>&1
	grep -F "Label 'on_if' does not name an enclosing statement" namedbad.output
	grep -F "Label 'on_decl' does not name an enclosing statement" namedbad.output
	grep -F "Label 'on_brace' does not name an enclosing statement" namedbad.output
	grep -F "Cannot continue switch 'sel'" namedbad.output
	grep -F "Label 'missing' does not name an enclosing statement" namedbad.output
	grep -F "Label 'done' does not name an enclosing statement" namedbad.output
	grep -F "Out of context" namedbad.output && exit 1 || true
	rm -f namedbad.o namedbad.output

# _Generic rejects a miss with no default, a second default, a missing colon,
# and an association that is not a type.
.PHONY: test_generic_bad
test_generic_bad: generic_bad.c
	-zcc +test -vn -c -compiler=sccz80 $< -o generic_bad.o > generic_bad.output 2>&1
	grep -F "No _Generic association matches the controlling type" generic_bad.output
	grep -F "_Generic has more than one default association" generic_bad.output
	grep -F "Missing token, expecting : got 4" generic_bad.output
	grep -F "_Generic expects a type name or default" generic_bad.output
	rm -f generic_bad.o generic_bad.output

# typeof rejects a missing parenthesis, an empty operand, and a comma.
.PHONY: test_typeof_bad
test_typeof_bad: typeof_bad.c
	-zcc +test -vn -c -compiler=sccz80 $< -o typeof_bad.o > typeof_bad.output 2>&1
	grep -F "Missing token, expecting ( got x" typeof_bad.output
	grep -F "typeof needs a type or an expression" typeof_bad.output
	grep -F "Missing token, expecting ) got ," typeof_bad.output
	rm -f typeof_bad.o typeof_bad.output

# inline names a function specifier. An object is diagnosed. A function is not.
.PHONY: test_inline_obj
test_inline_obj: inline_obj.c
	-zcc +test -vn -c -compiler=sccz80 $< -o inline_obj.o > inline_obj.output 2>&1
	test `grep -c -F "inline is only permitted on a function" inline_obj.output` -eq 10
	rm -f inline_obj.o inline_obj.output

# square is internal. cube is published. Both calls stay calls.
.PHONY: test_inline_linkage
test_inline_linkage: inline.c
	zcc +test -vn -a -I../../framework -compiler=sccz80 inline.c -o inline_link.opt
	grep -x -F '._square' inline_link.opt
	grep -x -F '._cube' inline_link.opt
	grep -x -F '	call	_square' inline_link.opt
	grep -x -F '	call	_cube' inline_link.opt
	grep -x -F '	GLOBAL	_cube' inline_link.opt
	grep -x -F '	GLOBAL	_square' inline_link.opt && exit 1 || true
	rm -f inline_link.opt

# foo and hidden are internal. published is published. typed is the explicit path.
.PHONY: test_static_kr_linkage
test_static_kr_linkage: static_kr.c
	zcc +test -vn -a -I../../framework -compiler=sccz80 static_kr.c -o static_kr.opt
	grep -x -F '._foo' static_kr.opt
	grep -x -F '._published' static_kr.opt
	grep -x -F '._typed' static_kr.opt
	grep -x -F '._hidden' static_kr.opt
	grep -x -F '	GLOBAL	_published' static_kr.opt
	grep -x -F '	GLOBAL	_foo' static_kr.opt && exit 1 || true
	grep -x -F '	GLOBAL	_typed' static_kr.opt && exit 1 || true
	grep -x -F '	GLOBAL	_hidden' static_kr.opt && exit 1 || true
	rm -f static_kr.opt

# f(); is a declaration. The label ._f would be a definition.
.PHONY: test_impldecl
test_impldecl: impldecl.c
	zcc +test -vn -a -compiler=sccz80 impldecl.c -o impldecl.opt
	grep -x -F '	GLOBAL	_f' impldecl.opt
	grep -x -F '._f' impldecl.opt && exit 1 || true
	rm -f impldecl.opt
	printf '%s\n' 'x;' 'int main(void){ return 0; }' > implbare.c
	-zcc +test -vn -c -compiler=sccz80 implbare.c -o implbare.o > implbare.output 2>&1
	grep -F "Missing token, expecting ( got ;" implbare.output
	rm -f implbare.c implbare.o implbare.output

# A second partial designator, and an overlapping union bitfield, are fatal.
.PHONY: test_desigoverlap
test_desigoverlap: desig_chain.c desig_mix.c desig_anon.c desig_arr.c desig_ubits.c
	-zcc +test -vn -c -compiler=$(COMPILER) desig_chain.c -o desig_chain.o > desig_chain.output 2>&1
	grep -F "Partial designated initialisers for the same member are not supported" desig_chain.output
	-zcc +test -vn -c -compiler=$(COMPILER) desig_mix.c -o desig_mix.o > desig_mix.output 2>&1
	grep -F "Partial designated initialisers for the same member are not supported" desig_mix.output
	-zcc +test -vn -c -compiler=$(COMPILER) desig_anon.c -o desig_anon.o > desig_anon.output 2>&1
	grep -F "Partial designated initialisers for the same member are not supported" desig_anon.output
	-zcc +test -vn -c -compiler=$(COMPILER) desig_arr.c -o desig_arr.o > desig_arr.output 2>&1
	grep -F "Partial designated initialisers for the same member are not supported" desig_arr.output
	-zcc +test -vn -c -compiler=$(COMPILER) desig_ubits.c -o desig_ubits.o > desig_ubits.output 2>&1
	grep -F "Overlapping bitfield designators are not supported" desig_ubits.output
	rm -f desig_chain.o desig_mix.o desig_anon.o desig_arr.o desig_ubits.o \
		desig_chain.output desig_mix.output desig_anon.output desig_arr.output desig_ubits.output

# Each file is already invalid. Recovery must add no second diagnostic.
.PHONY: test_declskip
test_declskip: declskip_str.c declskip_brace.c
	-zcc +test -vn -c -compiler=sccz80 declskip_str.c -o declskip_str.o > declskip_str.output 2>&1
	grep -F "Typedef 'Tstr' is not a variable" declskip_str.output
	test `grep -c -E ": (fatal )?error:" declskip_str.output` -eq 1
	-zcc +test -vn -c -compiler=sccz80 declskip_brace.c -o declskip_brace.o > declskip_brace.output 2>&1
	grep -F "Typedef 'Tbr' is not a variable" declskip_brace.output
	test `grep -c -E ": (fatal )?error:" declskip_brace.output` -eq 1
	rm -f declskip_str.o declskip_brace.o declskip_str.output declskip_brace.output

# Ticks does not loop an I/O port back to in. Lock the spelling in the asm.
.PHONY: test_declspec_sfr
test_declspec_sfr: declspec.c
	zcc +test -vn -a -I../../framework -compiler=$(COMPILER) declspec.c -o declspec_sfr.opt
	grep -F "defc	_io_port" declspec_sfr.opt
	grep -F "in	a,(_io_port)" declspec_sfr.opt
	grep -F "out	(_io_port),a" declspec_sfr.opt
	grep -F "defc	_sfr_ul" declspec_sfr.opt
	grep -F "defc	_sfr_cc" declspec_sfr.opt
	grep -F "defc	_sfr_l" declspec_sfr.opt
	grep -F "call	l_push_di" declspec_sfr.opt
	grep -F "call	l_pop_ei" declspec_sfr.opt
	rm -f declspec_sfr.opt

# 8080 and VM1: a bare __interrupt keeps one di.
# __interrupt(0) and a critical interrupt add no di.
# Four ei: bare entry, bare block, numbered epilogue, critical numbered epilogue.
# Each handler returns with ret.
# 8085 keeps the block with l_push_di and l_pop_ei.
# Three ei: bare entry, numbered epilogue, critical numbered epilogue.
# gbz80 uses reti for a maskable handler and ret for __critical __interrupt.
# Z80 uses reti for a maskable handler and retn for __critical __interrupt.
# Rabbit interrupt blocks keep ipset 3 and ipres. A critical interrupt does too.
# Two plain handlers are two ipset and four ipres. The two critical handlers
# add two ipset and three ipres.
.PHONY: test_critical_isr
test_critical_isr: critical_isr.c
	zcc +test -vn -clib=8080 -compiler=$(COMPILER) -S $< -o critical_isr.asm
	test `grep -c '^	di$$' critical_isr.asm` -eq 1
	test `grep -c '^	ei$$' critical_isr.asm` -eq 4
	test `grep -c '^	ret$$' critical_isr.asm` -eq 4
	grep -E '^	reti$$' critical_isr.asm && exit 1 || true
	grep -E '^	retn$$' critical_isr.asm && exit 1 || true
	rm -f critical_isr.asm
	zcc +test -vn -clib=8085 -compiler=$(COMPILER) -S $< -o critical_isr.asm
	test `grep -c '^	di$$' critical_isr.asm` -eq 0
	test `grep -c '^	ei$$' critical_isr.asm` -eq 3
	test `grep -c '^	ret$$' critical_isr.asm` -eq 4
	grep -E '^	reti$$' critical_isr.asm && exit 1 || true
	grep -E '^	retn$$' critical_isr.asm && exit 1 || true
	rm -f critical_isr.asm
	zcc +test -vn -clib=vm1 -compiler=$(COMPILER) -S $< -o critical_isr.asm
	test `grep -c '^	di$$' critical_isr.asm` -eq 1
	test `grep -c '^	ei$$' critical_isr.asm` -eq 4
	test `grep -c '^	ret$$' critical_isr.asm` -eq 4
	grep -E '^	reti$$' critical_isr.asm && exit 1 || true
	grep -E '^	retn$$' critical_isr.asm && exit 1 || true
	rm -f critical_isr.asm
	zcc +test -vn -clib=gbz80 -compiler=$(COMPILER) -S $< -o critical_isr.asm
	test `grep -c '^	di$$' critical_isr.asm` -eq 1
	test `grep -c '^	ei$$' critical_isr.asm` -eq 4
	test `grep -c '^	ret$$' critical_isr.asm` -eq 1
	test `grep -c '^	reti$$' critical_isr.asm` -eq 3
	grep -E '^	retn$$' critical_isr.asm && exit 1 || true
	rm -f critical_isr.asm
	zcc +test -vn -compiler=$(COMPILER) -S $< -o critical_isr.asm
	test `grep -c '^	ei$$' critical_isr.asm` -eq 3
	test `grep -c '^	reti$$' critical_isr.asm` -eq 3
	test `grep -c '^	retn$$' critical_isr.asm` -eq 1
	grep -E '^	ret$$' critical_isr.asm && exit 1 || true
	rm -f critical_isr.asm
	zcc +test -vn -clib=rabbit -compiler=$(COMPILER) -S $< -o critical_isr.asm
	test `grep -c '^	ipset	3$$' critical_isr.asm` -eq 4
	test `grep -c '^	ipres$$' critical_isr.asm` -eq 7
	grep -F "reti" critical_isr.asm
	rm -f critical_isr.asm

# This lock guards the stack offsets from the return fix.
# It is not the interrupt lock. Master records the argument at sp+4
# and emits l_gint8sp. This compiler keeps the argument at sp+2.
# The nested pair loads l_gint6sp.
.PHONY: test_critical_asm
test_critical_asm: critical.c
	zcc +test -vn -I../../framework -compiler=sccz80 -S $< -o critical.asm
	grep -F "parameter 'int x' at sp+2 size(2)" critical.asm
	grep -F "call	l_gint6sp" critical.asm
	grep -F "at sp+4 size(2)" critical.asm && exit 1 || true
	grep -F "l_gint8sp" critical.asm && exit 1 || true
	grep -F "	push	bc" critical.asm && exit 1 || true
	rm -f critical.asm

# break_out and goto_out each leave the statement: one leave on that
# path and the block leave. break_in and goto_in stay inside: the block
# leave only. suppressed is a critical function. Its inner statement
# pushes a word on a save cpu and emits nothing on a flagless cpu.
# Save cpus: four statement enters, plus the function and its statement.
# Flagless cpus: four statement enters, plus the function enter only.
.PHONY: test_critical_leave
test_critical_leave: critical_leave_asm.c
	zcc +test -vn -compiler=$(COMPILER) -S $< -o $@.lst
	test `grep -c 'l_push_di' $@.lst` -eq 6
	test `grep -c 'l_pop_ei' $@.lst` -eq 9
	test `grep -c '^	di$$' $@.lst` -eq 0
	test `grep -c '^	ei$$' $@.lst` -eq 0
	rm -f $@.lst
	zcc +test -vn -clib=8085 -compiler=$(COMPILER) -S $< -o $@.lst
	test `grep -c 'l_push_di' $@.lst` -eq 6
	test `grep -c 'l_pop_ei' $@.lst` -eq 9
	test `grep -c '^	di$$' $@.lst` -eq 0
	rm -f $@.lst
	zcc +test -vn -clib=8080 -compiler=$(COMPILER) -S $< -o $@.lst
	test `grep -c '^	di$$' $@.lst` -eq 5
	test `grep -c '^	ei$$' $@.lst` -eq 7
	rm -f $@.lst
	zcc +test -vn -clib=vm1 -compiler=$(COMPILER) -S $< -o $@.lst
	test `grep -c '^	di$$' $@.lst` -eq 5
	test `grep -c '^	ei$$' $@.lst` -eq 7
	rm -f $@.lst
	zcc +test -vn -clib=gbz80 -compiler=$(COMPILER) -S $< -o $@.lst
	test `grep -c '^	di$$' $@.lst` -eq 5
	test `grep -c '^	ei$$' $@.lst` -eq 7
	rm -f $@.lst
	zcc +test -vn -clib=rabbit -compiler=$(COMPILER) -S $< -o $@.lst
	test `grep -c '^	ipset	3$$' $@.lst` -eq 5
	test `grep -c '^	ipres$$' $@.lst` -eq 7
	rm -f $@.lst

# A return inside the statement leaves it, then the handler epilogue
# runs. The block leave and the closing epilogue follow that return.
# The bare break and the bare goto add a leave on that edge. Those two
# moves are what the Z80 and 8085 rows add over a return-only handler.
# 8080 bare is the di. Numbered and critical handlers add no di.
# 8085 keeps the statement with l_push_di. gbz80 uses reti except for
# __critical __interrupt. Z80 uses reti and retn the same way.
.PHONY: test_critical_leave_isr
test_critical_leave_isr: critical_leave_isr.c
	zcc +test -vn -clib=8080 -compiler=sccz80 -S $< -o $@.lst
	test `grep -c '^	di$$' $@.lst` -eq 3
	test `grep -c '^	ei$$' $@.lst` -eq 13
	test `grep -c '^	ret$$' $@.lst` -eq 10
	grep -E '^	reti$$' $@.lst && exit 1 || true
	grep -E '^	retn$$' $@.lst && exit 1 || true
	rm -f $@.lst
	zcc +test -vn -clib=8085 -compiler=sccz80 -S $< -o $@.lst
	test `grep -c '^	di$$' $@.lst` -eq 0
	test `grep -c '^	ei$$' $@.lst` -eq 7
	test `grep -c 'l_push_di' $@.lst` -eq 6
	test `grep -c 'l_pop_ei' $@.lst` -eq 12
	test `grep -c '^	ret$$' $@.lst` -eq 10
	grep -E '^	reti$$' $@.lst && exit 1 || true
	rm -f $@.lst
	zcc +test -vn -clib=vm1 -compiler=sccz80 -S $< -o $@.lst
	test `grep -c '^	di$$' $@.lst` -eq 3
	test `grep -c '^	ei$$' $@.lst` -eq 13
	test `grep -c '^	ret$$' $@.lst` -eq 10
	grep -E '^	reti$$' $@.lst && exit 1 || true
	rm -f $@.lst
	zcc +test -vn -clib=gbz80 -compiler=sccz80 -S $< -o $@.lst
	test `grep -c '^	di$$' $@.lst` -eq 3
	test `grep -c '^	ei$$' $@.lst` -eq 13
	test `grep -c '^	ret$$' $@.lst` -eq 2
	test `grep -c '^	reti$$' $@.lst` -eq 8
	grep -E '^	retn$$' $@.lst && exit 1 || true
	rm -f $@.lst
	zcc +test -vn -compiler=sccz80 -S $< -o $@.lst
	test `grep -c '^	ei$$' $@.lst` -eq 7
	test `grep -c 'l_push_di' $@.lst` -eq 6
	test `grep -c 'l_pop_ei' $@.lst` -eq 12
	test `grep -c '^	reti$$' $@.lst` -eq 8
	test `grep -c '^	retn$$' $@.lst` -eq 2
	grep -E '^	ret$$' $@.lst && exit 1 || true
	rm -f $@.lst
	zcc +test -vn -clib=rabbit -compiler=sccz80 -S $< -o $@.lst
	test `grep -c '^	ipset	3$$' $@.lst` -eq 6
	test `grep -c '^	ipres$$' $@.lst` -eq 19
	test `grep -c '^	ret$$' $@.lst` -eq 2
	test `grep -c '^	reti$$' $@.lst` -eq 8
	rm -f $@.lst

# A goto into a statement __critical is rejected. A case or default
# inside the block is a separate message. Nested statement __critical
# stays a fatal error. The same three messages are reported on each cpu.
INTO_CLIBS = z80 8080 8085 vm1 gbz80 rabbit rabbit4k rabbit6k z80n z180 ez80_z80 kc160 r800
.PHONY: test_critical_into
test_critical_into: critical_into.c
	@set -e; for clib in $(INTO_CLIBS); do \
	  if [ "$$clib" = z80 ]; then flags=""; else flags="-clib=$$clib"; fi; \
	  echo "critical_into $$clib"; \
	  zcc +test -vn -c -compiler=sccz80 $$flags $< -o critical_into.o > critical_into.output 2>&1 || true; \
	  test `grep -c -F "goto into __critical" critical_into.output` -eq 2; \
	  test `grep -c -F "case into __critical" critical_into.output` -eq 2; \
	  grep -q -F "Cannot nest __critical sections" critical_into.output; \
	done
	rm -f critical_into.o critical_into.output

# double_t is 6 bytes here (four values, 24 bytes). --genmath keeps that width.
test_autoinit.bin: $(SOURCES) autoinit.c
	$(call compile, -DGENMATH -DMATH_LIBRARY="\"\\\"Genmath\\\"\"", --genmath )
	$(runtest)

test_callee.bin: $(SOURCES) callee.c
	$(call compile,-lm)
	$(runtest)

test_fastcall_callee.bin: $(SOURCES) fastcall_callee.c
	$(call compile,-lm)
	$(runtest)

# The address of a fastcall function pointer used to travel through AF.
# 8080, 8085 and gbz80 do not keep every flag bit, so the call missed.
.PHONY: test_fnptrfast
test_fnptrfast: fnptrfast.c
	zcc +test -vn -compiler=sccz80 $< -o fnptrfast_z80.bin -m
	z88dk-ticks -w 30 fnptrfast_z80.bin
	zcc +test -vn -clib=8080 -compiler=sccz80 $< -o fnptrfast_8080.bin -m
	z88dk-ticks -w 30 -m8080 fnptrfast_8080.bin
	zcc +test -vn -clib=8085 -compiler=sccz80 $< -o fnptrfast_8085.bin -m
	z88dk-ticks -w 30 -m8085 fnptrfast_8085.bin
	zcc +test -vn -clib=gbz80 -compiler=sccz80 $< -o fnptrfast_gbz80.bin -m
	z88dk-ticks -w 30 -mgbz80 fnptrfast_gbz80.bin
	zcc +test -vn -clib=vm1 -compiler=sccz80 $< -o fnptrfast_vm1.bin -m
	z88dk-ticks -w 30 -mvm1 fnptrfast_vm1.bin
	rm -f fnptrfast_z80.bin fnptrfast_8080.bin fnptrfast_8085.bin fnptrfast_gbz80.bin fnptrfast_vm1.bin
	rm -f fnptrfast_z80.map fnptrfast_8080.map fnptrfast_8085.map fnptrfast_gbz80.map fnptrfast_vm1.map

# -set-r2l-by-default still honours an explicit __smallc. An indirect
# __stdc call reverses once, so each form returns 34.
.PHONY: test_stdcorder_r2l
test_stdcorder_r2l: stdcorder_r2l.c
	zcc +test -vn -compiler=sccz80 -set-r2l-by-default $< -o stdcorder_r2l_z80.bin -m
	z88dk-ticks -w 30 stdcorder_r2l_z80.bin
	zcc +test -vn -clib=8080 -compiler=sccz80 -set-r2l-by-default $< -o stdcorder_r2l_8080.bin -m
	z88dk-ticks -w 30 -m8080 stdcorder_r2l_8080.bin
	zcc +test -vn -clib=8085 -compiler=sccz80 -set-r2l-by-default $< -o stdcorder_r2l_8085.bin -m
	z88dk-ticks -w 30 -m8085 stdcorder_r2l_8085.bin
	zcc +test -vn -clib=gbz80 -compiler=sccz80 -set-r2l-by-default $< -o stdcorder_r2l_gbz80.bin -m
	z88dk-ticks -w 30 -mgbz80 stdcorder_r2l_gbz80.bin
	zcc +test -vn -clib=vm1 -compiler=sccz80 -set-r2l-by-default $< -o stdcorder_r2l_vm1.bin -m
	z88dk-ticks -w 30 -mvm1 stdcorder_r2l_vm1.bin
	rm -f stdcorder_r2l_z80.bin stdcorder_r2l_8080.bin stdcorder_r2l_8085.bin stdcorder_r2l_gbz80.bin stdcorder_r2l_vm1.bin
	rm -f stdcorder_r2l_z80.map stdcorder_r2l_8080.map stdcorder_r2l_8085.map stdcorder_r2l_gbz80.map stdcorder_r2l_vm1.map

# (long)1E5 is folded by sccz80 and calls ifix on 80cc.
test_constlit.bin: $(SOURCES) constlit.c
	$(call compile,-lm)
	$(runtest)

test_compare.bin: $(SOURCES) compare.c
	$(call compile, $(OPT_CODE_SPEED),)
	$(runtest)

# The running binary is built with --opt-code-speed so ticks executes the
# byte chain. 80cc leaves OPT_CODE_SPEED empty and keeps its own dispatcher.
test_switchbyte.bin: $(SOURCES) switchbyte.c
	$(call compile, $(OPT_CODE_SPEED),)
	$(runtest)

test_8080_switchbyte.bin: $(SOURCES) switchbyte.c
	$(call compile_8080, $(OPT_CODE_SPEED),)
	$(runtest_8080)

test_8085_switchbyte.bin: $(SOURCES) switchbyte.c
	$(call compile_8085, $(OPT_CODE_SPEED),)
	$(runtest_8085)

test_gbz80_switchbyte.bin: $(SOURCES) switchbyte.c
	$(call compile_gbz80, $(OPT_CODE_SPEED),)
	$(runtest_gbz80)

# Listings: switchbyte fires, constmul does not, char and out-of-range stay.
.PHONY: test_switchbyte_asm
test_switchbyte_asm: switchbyte.c
	@set -e; \
	d=/tmp/switchbyte-asm-$$$$; \
	rm -rf "$$d"; mkdir -p "$$d"; \
	trap 'rm -rf "$$d"' EXIT; \
	body() { awk -v fn="._$$2" '$$0 == fn { p = 1; next } p && /^[.]_/ { exit } p { print }' "$$1"; }; \
	has_call() { body "$$1" "$$2" | grep -q "^[[:space:]]*call[[:space:]]*$$3$$"; }; \
	has_guard() { body "$$1" "$$2" | awk 'BEGIN { s = 0 } /^[[:space:]]*ld[[:space:]]+a,h$$/ { s = 1; next } s == 1 && /^[[:space:]]*or[[:space:]]+a$$/ { s = 2; next } s == 2 && /^[[:space:]]*jp[[:space:]]+nz,/ { found = 1; exit } { s = 0 } END { exit !found }'; }; \
	same() { body "$$1" "$$3" > "$$d/a.lst"; body "$$2" "$$3" > "$$d/b.lst"; diff -q "$$d/a.lst" "$$d/b.lst" >/dev/null; }; \
	zcc +test -vn -compiler=sccz80 -I../../framework -O0 -a switchbyte.c -o "$$d/off0.opt"; \
	zcc +test -vn -compiler=sccz80 -I../../framework -O0 -a -Cc--opt-code-speed=switchbyte switchbyte.c -o "$$d/byte0.opt"; \
	zcc +test -vn -compiler=sccz80 -I../../framework -O0 -a -Cc--opt-code-speed=constmul switchbyte.c -o "$$d/mul0.opt"; \
	zcc +test -vn -compiler=sccz80 -I../../framework -a switchbyte.c -o "$$d/off2.opt"; \
	zcc +test -vn -compiler=sccz80 -I../../framework -a -Cc--opt-code-speed=switchbyte switchbyte.c -o "$$d/byte2.opt"; \
	zcc +test -vn -compiler=sccz80 -I../../framework -a -Cc--opt-code-speed=all switchbyte.c -o "$$d/all2.opt"; \
	for fn in sw_int sw_mask sw_mask_uc sw_short sw_ushort sw_uint sw_nodef sw_fall sw_falldef sw_one sw_eight sw_plus sw_nest sw_deepdef sw_duff sw_vol; do \
	  if has_call "$$d/byte0.opt" $$fn l_case; then echo "switchbyte still calls l_case in $$fn"; exit 1; fi; \
	  if has_guard "$$d/byte0.opt" $$fn; then :; else echo "switchbyte missing high-byte guard in $$fn"; exit 1; fi; \
	  if has_call "$$d/off0.opt" $$fn l_case; then :; else echo "default path missing l_case in $$fn"; exit 1; fi; \
	  if has_call "$$d/mul0.opt" $$fn l_case; then :; else echo "constmul lost l_case in $$fn"; exit 1; fi; \
	  if has_guard "$$d/mul0.opt" $$fn; then echo "constmul emitted the byte guard in $$fn"; exit 1; fi; \
	  if has_guard "$$d/byte2.opt" $$fn; then :; else echo "-O2 switchbyte missing guard in $$fn"; exit 1; fi; \
	  if has_call "$$d/byte2.opt" $$fn l_case; then echo "-O2 switchbyte still calls l_case in $$fn"; exit 1; fi; \
	  if has_guard "$$d/all2.opt" $$fn; then :; else echo "all missing guard in $$fn"; exit 1; fi; \
	  if has_call "$$d/all2.opt" $$fn l_case; then echo "all still calls l_case in $$fn"; exit 1; fi; \
	done; \
	for fn in sw_char sw_schar sw_wide sw_nine sw_long sw_longbyte sw_ll sw_none; do \
	  if same "$$d/off0.opt" "$$d/byte0.opt" $$fn; then :; else echo "switchbyte changed $$fn at -O0"; exit 1; fi; \
	  if same "$$d/off2.opt" "$$d/byte2.opt" $$fn; then :; else echo "switchbyte changed $$fn at -O2"; exit 1; fi; \
	done; \
	if has_call "$$d/byte0.opt" sw_wide l_case; then :; else echo "case 256 missing l_case"; exit 1; fi; \
	if has_call "$$d/byte0.opt" sw_nine l_case; then :; else echo "nine labels missing l_case"; exit 1; fi; \
	if has_call "$$d/byte0.opt" sw_none l_case; then :; else echo "no-case switch missing l_case"; exit 1; fi; \
	if has_call "$$d/off0.opt" sw_int l_case; then :; else echo "no speed flag missing l_case"; exit 1; fi; \
	if has_call "$$d/byte0.opt" sw_longbyte l_long_case; then :; else echo "long switch missing l_long_case"; exit 1; fi; \
	if has_call "$$d/byte0.opt" sw_ll l_i64_case; then :; else echo "long long switch missing l_i64_case"; exit 1; fi; \
	if has_call "$$d/byte0.opt" sw_enum l_case; then :; \
	elif has_guard "$$d/byte0.opt" sw_enum; then :; \
	else echo "enum switch has neither l_case nor the byte guard"; exit 1; fi; \
	for cpu in 8080 8085 gbz80; do \
	  zcc +test -vn -clib=$$cpu -compiler=sccz80 -I../../framework -O0 -a -Cc--opt-code-speed=switchbyte switchbyte.c -o "$$d/$$cpu.opt"; \
	  zcc +test -vn -clib=$$cpu -compiler=sccz80 -I../../framework -O0 -a switchbyte.c -o "$$d/$${cpu}off.opt"; \
	  if has_guard "$$d/$$cpu.opt" sw_int; then :; else echo "$$cpu missing guard"; exit 1; fi; \
	  if has_call "$$d/$$cpu.opt" sw_int l_case; then echo "$$cpu sw_int calls l_case"; exit 1; fi; \
	  if has_call "$$d/$$cpu.opt" sw_wide l_case; then :; else echo "$$cpu case 256 missing l_case"; exit 1; fi; \
	  if has_call "$$d/$$cpu.opt" sw_nine l_case; then :; else echo "$$cpu nine labels missing l_case"; exit 1; fi; \
	  if same "$$d/$${cpu}off.opt" "$$d/$$cpu.opt" sw_char; then :; else echo "$$cpu char switch changed"; exit 1; fi; \
	  if has_call "$$d/$${cpu}off.opt" sw_int l_case; then :; else echo "$$cpu without the flag missing l_case"; exit 1; fi; \
	done; \
	printf '%s\n' 'int f(int x){switch(x){case 1: return 1; case 1: return 2; default: return 0;}}' > "$$d/dup.c"; \
	if zcc +test -vn -c -compiler=sccz80 -Cc--opt-code-speed=switchbyte "$$d/dup.c" -o "$$d/dup.o" > "$$d/dup.out" 2>&1; then \
	  echo "duplicate case was accepted"; exit 1; \
	fi; \
	grep -F "Duplicate case value" "$$d/dup.out" >/dev/null; \
	if zcc +test -vn -c -compiler=sccz80 "$$d/dup.c" -o "$$d/dupoff.o" > "$$d/dupoff.out" 2>&1; then \
	  echo "duplicate case was accepted without the flag"; exit 1; \
	fi; \
	grep -F "Duplicate case value" "$$d/dupoff.out" >/dev/null

# Cast of one unsigned-char + uses add a,l. A wider use keeps add hl,de.
# __sfr does not take the byte add: the port load is not the ld l,(hl) path.
.PHONY: test_castadd_asm
test_castadd_asm: castadd.c
	@set -e; \
	d=/tmp/castadd-asm-$$$$; \
	rm -rf "$$d"; mkdir "$$d"; \
	trap 'rm -rf "$$d"' EXIT; \
	body() { awk -v fn="._$$2" '$$0 == fn { p = 1; next } p && /^[.]_/ { exit } p { print }' "$$1"; }; \
	byte() { body "$$1" "$$2" | awk 'BEGIN { ok = 0 } $$0 ~ /^[[:space:]]*ld[[:space:]]+a,e$$/ { g = 1; next } g && $$0 ~ /^[[:space:]]*add[[:space:]]+a,l$$/ { a = 1; g = 0; next } a && $$0 ~ /^[[:space:]]*ld[[:space:]]+l,a$$/ { ok = 1; a = 0; next } { g = 0; a = 0 } END { exit ok ? 0 : 1 }'; }; \
	has_wide() { body "$$1" "$$2" | grep -q '[[:space:]]add[[:space:]]\+hl,de$$'; }; \
	no_byte() { if byte "$$1" "$$2"; then echo "byte add fired in $$2"; exit 1; fi; }; \
	zcc +test -vn -compiler=sccz80 -I../../framework -O0 -a castadd.c -o "$$d/o0.opt"; \
	zcc +test -vn -compiler=sccz80 -I../../framework -a castadd.c -o "$$d/o2.opt"; \
	for fn in add_global add_local add_ptr add_post add_mem add_vol add_paren add_comma_keep add_arg add_mul add_band add_band_u; do \
	  if byte "$$d/o0.opt" $$fn; then :; else echo "missing byte add in $$fn at -O0"; exit 1; fi; \
	  if byte "$$d/o2.opt" $$fn; then :; else echo "missing byte add in $$fn at -O2"; exit 1; fi; \
	  if has_wide "$$d/o0.opt" $$fn; then echo "wide add still in $$fn"; exit 1; fi; \
	done; \
	body "$$d/o2.opt" add_global | grep -q 'ld[[:space:]]\+hl,(_gb)$$'; \
	body "$$d/o2.opt" add_global | grep -q 'ld[[:space:]]\+h,0$$'; \
	if body "$$d/o2.opt" add_global | grep -q 'ld[[:space:]]\+h,d$$'; then \
	  echo "add_global rewrote ld h,0"; exit 1; \
	fi; \
	body "$$d/o2.opt" add_mul | grep -q 'ld[[:space:]]\+hl,_gb$$'; \
	if body "$$d/o2.opt" add_mul | grep -q 'ld[[:space:]]\+hl,(_gb)$$'; then \
	  echo "add_mul folded a live H"; exit 1; \
	fi; \
	body "$$d/o2.opt" add_widen | grep -q 'ld[[:space:]]\+hl,(_gs)$$'; \
	body "$$d/o2.opt" add_widen | grep -q 'ld[[:space:]]\+h,0$$'; \
	for fn in add_idx add_sum add_outer; do \
	  if byte "$$d/o0.opt" $$fn; then :; else echo "missing byte add in $$fn"; exit 1; fi; \
	  if byte "$$d/o2.opt" $$fn; then :; else echo "missing -O2 byte add in $$fn"; exit 1; fi; \
	  if has_wide "$$d/o0.opt" $$fn; then :; else echo "$$fn lost its wide add"; exit 1; fi; \
	done; \
	for fn in add_chain add_const add_lit add_acc add_signed add_cmp add_cmpparen add_and add_assign add_assign_full add_nocast add_shift add_sub add_wide add_later add_tern add_comma_drop add_call_right add_bang add_bang_group add_bang_dbl add_bang_mem add_bang_ptr add_bang_local add_eq add_eq_u add_ne add_ne_u add_lt add_lt_u add_gt add_le add_ge add_div add_mod add_shl add_shr add_mul_eq add_mul_gt add_mul_lhs add_eq_mul; do \
	  no_byte "$$d/o0.opt" $$fn; \
	  no_byte "$$d/o2.opt" $$fn; \
	done; \
	for cpu in 8080 8085 gbz80; do \
	  zcc +test -vn -clib=$$cpu -compiler=sccz80 -I../../framework -O0 -a castadd.c -o "$$d/$$cpu.opt"; \
	  if byte "$$d/$$cpu.opt" add_global; then :; else echo "$$cpu missing byte add"; exit 1; fi; \
	  no_byte "$$d/$$cpu.opt" add_signed; \
	  no_byte "$$d/$$cpu.opt" add_chain; \
	  no_byte "$$d/$$cpu.opt" add_cmp; \
	  no_byte "$$d/$$cpu.opt" add_eq; \
	  no_byte "$$d/$$cpu.opt" add_div; \
	  no_byte "$$d/$$cpu.opt" add_mul_eq; \
	done; \
	for cpu in 8080 8085 gbz80; do \
	  zcc +test -vn -clib=$$cpu -compiler=sccz80 -I../../framework -O2 -a castadd.c -o "$$d/$$cpu-O2.opt"; \
	  if byte "$$d/$$cpu-O2.opt" add_global; then :; else echo "$$cpu -O2 missing byte add"; exit 1; fi; \
	  body "$$d/$$cpu-O2.opt" add_global | grep -q 'ld[[:space:]]\+h,0$$'; \
	  if body "$$d/$$cpu-O2.opt" add_global | grep -q 'ld[[:space:]]\+h,d$$'; then \
	    echo "$$cpu rewrote ld h,0"; exit 1; \
	  fi; \
	  if [ $$cpu = gbz80 ]; then \
	    body "$$d/$$cpu-O2.opt" add_global | grep -q 'ld[[:space:]]\+hl,_gb$$'; \
	    if body "$$d/$$cpu-O2.opt" add_global | grep -q 'ld[[:space:]]\+hl,(_gb)$$'; then \
	      echo "gbz80 folded ld hl,(nn)"; exit 1; \
	    fi; \
	  else \
	    body "$$d/$$cpu-O2.opt" add_global | grep -q 'ld[[:space:]]\+hl,(_gb)$$'; \
	  fi; \
	done; \
	printf '%s\n' '__sfr __at 0xD0 unsigned char S;' 'unsigned char gb;' 'unsigned char add_sfr(void){return (unsigned char)(S + gb);}' 'unsigned char add_sfrb(void){return (unsigned char)(gb + S);}' > "$$d/sfr.c"; \
	zcc +test -vn -compiler=sccz80 -O0 -a "$$d/sfr.c" -o "$$d/sfr.opt"; \
	no_byte "$$d/sfr.opt" add_sfr; \
	no_byte "$$d/sfr.opt" add_sfrb; \
	printf '%s\n' 'unsigned char gs, gb, gc;' 'unsigned char add_comma_bare(void){return (unsigned char)(gs + gb, gc);}' > "$$d/comma.c"; \
	zcc +test -vn -compiler=sccz80 -O0 -a "$$d/comma.c" -o "$$d/comma.opt"; \
	no_byte "$$d/comma.opt" add_comma_bare; \
	if has_wide "$$d/comma.opt" add_comma_bare; then :; else echo "bare comma lost the wide add"; exit 1; fi; \
	printf '%s\n' 'static unsigned char ga, gb;' 'static double dv;' \
	  'unsigned char f_scale(void){return (unsigned char)(0.00390625 * (ga + gb));}' \
	  'unsigned char f_half(void){return (unsigned char)(0.5 * (ga + gb));}' \
	  'unsigned char f_var(void){return (unsigned char)(dv * (ga + gb));}' \
	  'unsigned char f_nest(void){return (unsigned char)(0.5 * (0.5 + (ga + gb)));}' \
	  'unsigned char f_sub(void){return (unsigned char)(200.5 - (ga + gb));}' \
	  'unsigned char f_left_mul(void){return (unsigned char)((ga + gb) * 0.5);}' \
	  'unsigned char f_left_sub(void){return (unsigned char)((ga + gb) - 0.5);}' \
	  'unsigned char f_left_add(void){return (unsigned char)((ga + gb) + 0.5);}' > "$$d/dec.c"; \
	zcc +test -vn -compiler=sccz80 -O0 -a "$$d/dec.c" -o "$$d/dec0.opt"; \
	zcc +test -vn -compiler=sccz80 -O2 -a "$$d/dec.c" -o "$$d/dec2.opt"; \
	for fn in f_scale f_half f_var f_nest f_sub f_left_mul f_left_sub f_left_add; do \
	  no_byte "$$d/dec0.opt" $$fn; \
	  no_byte "$$d/dec2.opt" $$fn; \
	done

# A volatile read stays in the emitted code through an operator, a pointer
# to a volatile aggregate, or a discarded comma operand, at -O0 and -O2.
.PHONY: test_compare_volatile_asm
test_compare_volatile_asm: compare_volatile.c
	@set -e; \
	d=/tmp/compare-volatile-asm-$$$$; \
	rm -rf "$$d"; mkdir "$$d"; \
	trap 'rm -rf "$$d"' EXIT; \
	body() { awk -v fn="._$$2" '$$0 == fn { p = 1; next } p && /^[.]_/ { exit } p { print }' "$$1"; }; \
	has() { body "$$1" "$$2" | grep -q "$$3"; }; \
	for opt in O0 O2; do \
	  if [ "$$opt" = O0 ]; then of=-O0; else of=; fi; \
	  zcc +test -vn -compiler=sccz80 $$of -a compare_volatile.c -o "$$d/$$opt.opt"; \
	  for fn in direct add0 or0 andmask not shl0 mul1 comma comma_in discard cond cond11 cmpvol cast neg and_nonfinal or_nonfinal not_and_nonfinal and_gt_nonfinal final_and final_or; do \
	    if has "$$d/$$opt.opt" cv_$$fn '_cv_value'; then :; else echo "missing volatile load in cv_$$fn at $$opt"; exit 1; fi; \
	  done; \
	  body "$$d/$$opt.opt" cv_member | grep -q '_cv_s' || { echo "missing member load at $$opt"; exit 1; }; \
	  body "$$d/$$opt.opt" cv_member | grep -q 'l_gint' || { echo "missing member read at $$opt"; exit 1; }; \
	  body "$$d/$$opt.opt" cv_arrow | grep -q '_cv_sp' || { echo "missing arrow pointer load at $$opt"; exit 1; }; \
	  body "$$d/$$opt.opt" cv_arrow | grep -q 'l_gint' || { echo "missing arrow read at $$opt"; exit 1; }; \
	  body "$$d/$$opt.opt" cv_rd_pv | grep -q '_cv_pv' || { echo "missing pointee pointer load at $$opt"; exit 1; }; \
	  body "$$d/$$opt.opt" cv_rd_pv | grep -q 'l_gint' || { echo "missing pointee read at $$opt"; exit 1; }; \
	  has "$$d/$$opt.opt" cv_rd_vp '_cv_vp' || { echo "missing volatile pointer load at $$opt"; exit 1; }; \
	  has "$$d/$$opt.opt" cv_deref_pcast '_cv_target' || { echo "missing volatile pointer cast load at $$opt"; exit 1; }; \
	done;

# An unsigned-char shift stays on the 16-bit ladder, including
# (x << 1) ^ (((x >> 7) & 1) * C), a bare (x << 1) ^ (x >> 7), and
# a truncated x << n. z80 -O0 also requires add hl,hl. A bad octal
# digit and an out-of-range literal are not probed: this harness
# has no expect-warning step.
.PHONY: test_shiftxor_asm
test_shiftxor_asm: shiftxor.c
	@set -e; \
	d=/tmp/shiftxor-asm-$$$$; \
	rm -rf "$$d"; mkdir "$$d"; \
	trap 'rm -rf "$$d"' EXIT; \
	body() { awk -v fn="._$$2" '$$0 == fn { p = 1; next } p && /^[.]_/ && $$0 !~ /^[.]_auto_/ { exit } p { print }' "$$1"; }; \
	has_wide() { body "$$1" "$$2" | grep -q '[[:space:]]add[[:space:]]\+hl,hl$$'; }; \
	no_short() { if body "$$1" "$$2" | awk 'BEGIN { ok = 0 } $$0 ~ /^[[:space:]]*ld[[:space:]]+a,l$$/ { g = 1; next } g && $$0 ~ /^[[:space:]]*add[[:space:]]+a,a$$/ { ok = 1; exit } { g = 0 } END { exit ok ? 0 : 1 }'; then echo "shift-xor fired in $$2"; exit 1; fi; }; \
	twice() { n=$$(body "$$1" "$$2" | grep -c -E "$$3" || true); if [ "$$n" != 2 ]; then echo "$$2 has $$n of $$3"; exit 1; fi; }; \
	wides='wide_int bang and_r and_l or_r or_l eq_r eq_l ne_r ne_l lt_r lt_l div_op mod_op fmul fdiv boolc vol_ptr v_member_ptr v_member_idx v_agg_idx v_arrow_ptr arg_proto cnt_mul cnt_div cnt_mod cnt_var p_prec p_idxbase_bad p_idxbase_rev p_postinc paren_call init_int shl_signed fire paren_x idx_op mem_op init_local init_struct init_desig cnt_one shl_bare p_idxbase_ok idx_cast shl_plain'; \
	check_wide() { \
	  for fn in $$wides; do \
	    no_short "$$1" $$fn; \
	    if [ "$$2" = wide ]; then \
	      if has_wide "$$1" $$fn; then :; else echo "$$fn lost add hl,hl"; exit 1; fi; \
	    fi; \
	  done; \
	}; \
	zcc +test -vn -compiler=sccz80 -I../../framework -O0 -a shiftxor.c -o "$$d/o0.opt"; \
	zcc +test -vn -compiler=sccz80 -I../../framework -a shiftxor.c -o "$$d/o2.opt"; \
	check_wide "$$d/o0.opt" wide; \
	check_wide "$$d/o2.opt" nowide; \
	twice "$$d/o0.opt" idx_op 'ld[[:space:]]+hl,_buf$$'; \
	twice "$$d/o0.opt" mem_op 'ld[[:space:]]+hl,_gst$$'; \
	twice "$$d/o0.opt" vol_ptr 'ld[[:space:]]+hl,\(_vol_p\)([[:space:]]*;volatile)?$$'; \
	twice "$$d/o0.opt" v_member_ptr 'call[[:space:]]+l_gint'; \
	twice "$$d/o0.opt" v_member_idx 'ld[[:space:]]+hl,_vmem$$'; \
	twice "$$d/o0.opt" v_arrow_ptr 'ld[[:space:]]+hl,\(_vmem_p\)$$'; \
	twice "$$d/o0.opt" v_agg_idx 'ld[[:space:]]+hl,\(_vcell\)$$'; \
	for cpu in 8080 8085 gbz80; do \
	  zcc +test -vn -clib=$$cpu -compiler=sccz80 -I../../framework -O0 -a shiftxor.c -o "$$d/$$cpu.opt"; \
	  check_wide "$$d/$$cpu.opt" nowide; \
	done; \
	printf '%s\n' \
	  'struct bytecell { unsigned char m; };' \
	  'unsigned char bad_dot(struct bytecell *p){return (p->m << 1) ^ (((*p.m >> 7) & 1) * 27);}' \
	  > "$$d/dotbad.c"; \
	if zcc +test -vn -compiler=sccz80 -c "$$d/dotbad.c" -o "$$d/dotbad.o"; then \
	  echo "accepted *p.m on a pointer"; exit 1; \
	fi; \
	printf '%s\n' \
	  'unsigned char bad_call(unsigned char (*fp)(unsigned char)){return ((*fp)(1) << 1) ^ (((*fp(1) >> 7) & 1) * 27);}' \
	  > "$$d/callbad.c"; \
	if zcc +test -vn -compiler=sccz80 -c "$$d/callbad.c" -o "$$d/callbad.o"; then \
	  echo "accepted *fp(args) on a function pointer"; exit 1; \
	fi

# Decimal cast-add reads HL. -lm supplies the float runtime. Both
# optimisation levels discriminate sums 0, 4, 256 and 400.
test_castdec.bin: $(SOURCES) castdec.c
	$(call compile,-O0 -lm,)
	$(runtest)
	$(call compile,-O2 -lm,)
	$(runtest)

# Folded and runtime float comparisons stay int. -lm and --math32 are
# math32. --math16 --math32 adds the half-float library beside math32.
# math16 does not suppress -lm. vm1 has no math16_vm1.
test_genfloat_lm.bin: $(SOURCES) genfloat.c
	$(call compile,,-lm)
	$(runtest)

test_genfloat_math32.bin: $(SOURCES) genfloat.c
	$(call compile,,--math32)
	$(runtest)

test_genfloat_math16.bin: $(SOURCES) genfloat.c
	$(call compile,,--math16 --math32)
	$(runtest)

test_8080_genfloat_lm.bin: $(SOURCES) genfloat.c
	$(call compile_8080,,-lm)
	$(runtest_8080)

test_8080_genfloat_math32.bin: $(SOURCES) genfloat.c
	$(call compile_8080,,--math32)
	$(runtest_8080)

test_8080_genfloat_math16.bin: $(SOURCES) genfloat.c
	$(call compile_8080,,--math16 --math32)
	$(runtest_8080)

test_8085_genfloat_lm.bin: $(SOURCES) genfloat.c
	$(call compile_8085,,-lm)
	$(runtest_8085)

test_8085_genfloat_math32.bin: $(SOURCES) genfloat.c
	$(call compile_8085,,--math32)
	$(runtest_8085)

test_8085_genfloat_math16.bin: $(SOURCES) genfloat.c
	$(call compile_8085,,--math16 --math32)
	$(runtest_8085)

test_gbz80_genfloat_lm.bin: $(SOURCES) genfloat.c
	$(call compile_gbz80,,-lm)
	$(runtest_gbz80)

test_gbz80_genfloat_math32.bin: $(SOURCES) genfloat.c
	$(call compile_gbz80,,--math32)
	$(runtest_gbz80)

test_gbz80_genfloat_math16.bin: $(SOURCES) genfloat.c
	$(call compile_gbz80,,--math16 --math32)
	$(runtest_gbz80)

test_vm1_genfloat_lm.bin: $(SOURCES) genfloat.c
	$(call compile_vm1,,-lm)
	$(runtest_vm1)

test_vm1_genfloat_math32.bin: $(SOURCES) genfloat.c
	$(call compile_vm1,,--math32)
	$(runtest_vm1)

# The constant multiply budget: 127 and 511 are inlined instead of
# calling the helper, so the same value checks run over that path too.
test_mulscale_opt.bin: $(SOURCES) mulscale.c
	$(call compile, $(OPT_CODE_SPEED),)
	$(runtest)

# An unsigned struct subscript must call l_mult_u; a signed one keeps
# l_mult. The constmul build inlines the 127/511 scales and constants.
.PHONY: test_mulscale_codegen
test_mulscale_codegen: mulscale.c
	zcc +test -vn -compiler=sccz80 -I../../framework -S $< -o $@.lst
	grep -qE '^[[:space:]]+call[[:space:]]+l_mult_u$$' $@.lst
	grep -qE '^[[:space:]]+call[[:space:]]+l_mult$$' $@.lst
	zcc +test -vn -compiler=sccz80 -I../../framework -Cc--opt-code-speed=constmul -S $< -o $@_opt.lst
	grep -qE '^[[:space:]]+add[[:space:]]+hl,bc$$' $@_opt.lst
	grep -qE '^[[:space:]]+call[[:space:]]+l_mult' $@_opt.lst && exit 1 || true
	rm -f $@.lst $@_opt.lst

# Z80N l_mult is three hardware mul de. * 100 inlines when constmul is
# set. * 127 stays call l_mult. KC160, R800, and Rabbit keep their own
# multiply with the flag on.
.PHONY: test_z80n_constmul
test_z80n_constmul: constmul.c constmul127.c
	zcc +test -vn -compiler=sccz80 -clib=z80n -S $< -o $@_def.lst
	grep -qE '^[[:space:]]+call[[:space:]]+l_mult$$' $@_def.lst
	zcc +test -vn -compiler=sccz80 -clib=z80n -Cc--opt-code-speed=constmul -S $< -o $@_opt.lst
	grep -qE '^[[:space:]]+add[[:space:]]+hl,bc$$' $@_opt.lst
	grep -qE '^[[:space:]]+call[[:space:]]+l_mult' $@_opt.lst && exit 1 || true
	zcc +test -vn -compiler=sccz80 -clib=z80n -Cc--opt-code-speed=constmul -S constmul127.c -o $@_loss.lst
	grep -qE '^[[:space:]]+call[[:space:]]+l_mult$$' $@_loss.lst
	grep -qE '^[[:space:]]+add[[:space:]]+hl,bc$$' $@_loss.lst && exit 1 || true
	zcc +test -vn -compiler=sccz80 -clib=kc160 -Cc--opt-code-speed=constmul -S $< -o $@_kc.lst
	grep -qE '^[[:space:]]+mul[[:space:]]+de,hl$$' $@_kc.lst
	zcc +test -vn -compiler=sccz80 -mr800 -Cc--opt-code-speed=constmul -S $< -o $@_r8.lst
	grep -qE 'defb[[:space:]]+\$$ED,\$$D3' $@_r8.lst
	zcc +test -vn -compiler=sccz80 -clib=rabbit -Cc--opt-code-speed=constmul -S $< -o $@_rb.lst
	grep -qE '^[[:space:]]+mul$$' $@_rb.lst
	rm -f $@_def.lst $@_opt.lst $@_loss.lst $@_kc.lst $@_r8.lst $@_rb.lst

# 0x12345678 is not exact in a 24-bit mantissa. --genmath keeps the 6-byte value.
test_literal.bin: $(SOURCES) literal.c
	$(call compile,,--genmath)
	$(runtest)


# Double tests in fastcall_callee.c need -lm. The CPU pattern rule does not pass it.
test_8080_fastcall_callee.bin: $(SOURCES) fastcall_callee.c
	$(call compile_8080,-lm)
	$(runtest_8080)

test_8085_fastcall_callee.bin: $(SOURCES) fastcall_callee.c
	$(call compile_8085,-lm)
	$(runtest_8085)

test_vm1_fastcall_callee.bin: $(SOURCES) fastcall_callee.c
	$(call compile_vm1,-lm)
	$(runtest_vm1)

test_gbz80_fastcall_callee.bin: $(SOURCES) fastcall_callee.c
	$(call compile_gbz80,-lm)
	$(runtest_gbz80)

# unreachable() and nullptr_t exist in sdcc only with -std=c23 (80cc has them anyway)
ifneq ($(filter $(COMPILER),sdcc 80cc),)
test_stddefc23.bin: CFLAGS += -std=c23
endif

# Decimal guards in shiftxor.c need the float library. Both levels
# run on z80. The 8080 binary is the other-CPU spot.
test_shiftxor.bin: $(SOURCES) shiftxor.c
	$(call compile,-O0 -lm,)
	$(runtest)
	$(call compile,-O2 -lm,)
	$(runtest)

test_8080_shiftxor.bin: $(SOURCES) shiftxor.c
	$(call compile_8080,-O0 -lm,)
	$(runtest_8080)

test_8085_shiftxor.bin: $(SOURCES) shiftxor.c
	$(call compile_8085,-lm,)
	$(runtest_8085)

test_gbz80_shiftxor.bin: $(SOURCES) shiftxor.c
	$(call compile_gbz80,-lm,)
	$(runtest_gbz80)

test_condcarry.bin test_segments.bin test_floattruth.bin: test_%.bin: $(SOURCES) %.c
	$(call compile,-lm,)
	$(runtest)

test_8080_condcarry.bin test_8080_segments.bin test_8080_floattruth.bin: test_8080_%.bin: $(SOURCES) %.c
	$(call compile_8080,-lm,)
	$(runtest_8080)

test_8085_condcarry.bin test_8085_segments.bin test_8085_floattruth.bin: test_8085_%.bin: $(SOURCES) %.c
	$(call compile_8085,-lm,)
	$(runtest_8085)

test_vm1_condcarry.bin test_vm1_segments.bin test_vm1_floattruth.bin: test_vm1_%.bin: $(SOURCES) %.c
	$(call compile_vm1,-lm,)
	$(runtest_vm1)

test_gbz80_condcarry.bin test_gbz80_segments.bin test_gbz80_floattruth.bin: test_gbz80_%.bin: $(SOURCES) %.c
	$(call compile_gbz80,-lm,)
	$(runtest_gbz80)

test_z80n_condcarry.bin test_z80n_segments.bin test_z80n_floattruth.bin: test_z80n_%.bin: $(SOURCES) %.c
	$(call compile_z80n,-lm,)
	$(runtest_z80n)

test_r2ka_condcarry.bin test_r2ka_segments.bin test_r2ka_floattruth.bin: test_r2ka_%.bin: $(SOURCES) %.c
	$(call compile_r2ka,-lm,)
	$(runtest_r2ka)

test_r4k_condcarry.bin test_r4k_segments.bin test_r4k_floattruth.bin: test_r4k_%.bin: $(SOURCES) %.c
	$(call compile_r4k,-lm,)
	$(runtest_r4k)

test_r6k_condcarry.bin test_r6k_segments.bin test_r6k_floattruth.bin: test_r6k_%.bin: $(SOURCES) %.c
	$(call compile_r6k,-lm,)
	$(runtest_r6k)

test_kc160_condcarry.bin test_kc160_segments.bin test_kc160_floattruth.bin: test_kc160_%.bin: $(SOURCES) %.c
	$(call compile_kc160,-lm,)
	$(runtest_kc160)

test_%.bin: $(SOURCES) %.c
	$(compile)
	$(runtest)

test_8080_%.bin: $(SOURCES) %.c
	$(compile_8080)
	$(runtest_8080)

test_8085_%.bin: $(SOURCES) %.c
	$(compile_8085)
	$(runtest_8085)

test_vm1_%.bin: $(SOURCES) %.c
	$(compile_vm1)
	$(runtest_vm1)

test_gbz80_%.bin: $(SOURCES) %.c
	$(compile_gbz80)
	$(runtest_gbz80)

test_z80n_%.bin: $(SOURCES) %.c
	$(compile_z80n)
	$(runtest_z80n)

test_z180_%.bin: $(SOURCES) %.c
	$(compile_z180)
	$(runtest_z180)

test_ez80_z80_%.bin: $(SOURCES) %.c
	$(compile_ez80_z80)
	$(runtest_ez80_z80)

test_r800_%.bin: $(SOURCES) %.c
	$(compile_r800)
	$(runtest_r800)
	
test_r2ka_%.bin: $(SOURCES) %.c
	$(compile_r2ka)
	$(runtest_r2ka)

test_r4k_%.bin: $(SOURCES) %.c
	$(compile_r4k)
	$(runtest_r4k)

test_r6k_%.bin: $(SOURCES) %.c
	$(compile_r6k)
	$(runtest_r6k)

test_kc160_%.bin: $(SOURCES) %.c
	$(compile_kc160)
	$(runtest_kc160)


test_rc2014_%_CODE.bin: $(SOURCES) %.c
	$(compile_rc2014)
	$(runtest_rc2014)

clean:
	rm -f *.bin *.map $(OBJECTS) zcc_opt.def *~ *.lis

# Implicit declaration yields to a later convention keyword.
# An explicit declaration keeps its convention. sccz80 only.
# Leading __FASTCALL__ and __CALLEE__ are explicit. __LIB__ and
# __SAVEFRAME__ are not. A second extern that disagrees replaces
# the first and warns.
.PHONY: test_implconv
test_implconv: implconv_stdc.c implconv_smallc.c implconv_callee.c implconv_fast.c implconv_omit.c implconv_conflict.c implconv_proto.c implconv_reproto.c implconv_ordinary.c implconv_faststrip.c implconv_leadfast.c implconv_leadcallee.c implconv_leadsdcc.c implconv_leadproto.c implconv_leadadopt.c implconv_extern.c implconv_leadagree.c implconv_leadquiet.c implconv_twloc.c implconv_retmis.c implconv_ordinary.golden
	@set -e; \
	d=/tmp/implconv-$$$$; \
	rm -rf "$$d"; mkdir "$$d"; \
	trap 'rm -rf "$$d"' EXIT; \
	norm() { grep -v -e C_LINE -e 'compile time' -e '^[[:space:]]*MODULE[[:space:]]' -e '^;  Version:' "$$1"; }; \
	gbody() { awk '/^; Function g flags/ { p = 1 } p && /^; Function / && !/^; Function g flags/ { exit } p { print }' "$$1"; }; \
	need() { grep -F "$$1" "$$d/cc.log" >/dev/null || { echo "missing warning: $$1"; cat "$$d/cc.log"; exit 1; }; }; \
	forbid() { if grep -F "$$1" "$$d/cc.log" >/dev/null; then echo "unexpected warning: $$1"; cat "$$d/cc.log"; exit 1; fi; }; \
	build() { \
	  rm -f "$$d/t.bin" "$$d/cc.log"; \
	  ( cd "$$d" && zcc +test -vn -compiler=sccz80 "$$@" -o t.bin >cc.log 2>&1 ) || { echo "compile failed"; cat "$$d/cc.log"; exit 1; }; \
	}; \
	asmof() { \
	  rm -f "$$d/cell.asm" "$$d/a.log"; \
	  ( cd "$$d" && zcc +test -vn -compiler=sccz80 -a -o cell.asm "$$@" >a.log 2>&1 ) || { echo "asm failed"; cat "$$d/a.log"; exit 1; }; \
	}; \
	tick() { z88dk-ticks -w 30 "$$d/t.bin" >/dev/null || { echo "ticks failed: $$1"; exit 1; }; }; \
	has() { grep -F "$$1" "$$d/g.lst" >/dev/null || { echo "asm missing: $$1"; cat "$$d/g.lst"; exit 1; }; }; \
	build "$(CURDIR)/implconv_stdc.c"; \
	need "changes the calling convention"; \
	tick stdc; \
	asmof "$(CURDIR)/implconv_stdc.c"; \
	gbody "$$d/cell.asm" > "$$d/g.lst"; \
	has "Function g flags 0x00000000 __stdc"; \
	has "parameter 'int a' at 2"; \
	has "parameter 'int b' at 4"; \
	build -set-r2l-by-default "$(CURDIR)/implconv_smallc.c"; \
	need "changes the calling convention"; \
	tick smallc; \
	rm -f "$$d/cell.asm" "$$d/a.log"; \
	( cd "$$d" && zcc +test -vn -compiler=sccz80 -set-r2l-by-default -a -o cell.asm "$(CURDIR)/implconv_smallc.c" >a.log 2>&1 ); \
	gbody "$$d/cell.asm" > "$$d/g.lst"; \
	has "Function g flags 0x00000200 __smallc"; \
	has "parameter 'int b' at sp+2"; \
	has "parameter 'int a' at sp+4"; \
	build "$(CURDIR)/implconv_callee.c"; \
	need "changes the calling convention"; \
	tick callee; \
	asmof "$(CURDIR)/implconv_callee.c"; \
	gbody "$$d/cell.asm" > "$$d/g.lst"; \
	has "Function g flags 0x00000240 __smallc __z88dk_callee"; \
	awk 'BEGIN { s = 0 } $$0 ~ /^[[:space:]]*pop[[:space:]]+bc$$/ { if (s == 0) s = 1; next } $$0 ~ /^[[:space:]]*pop[[:space:]]+af$$/ { if (s == 1 || s == 2) s++; next } $$0 ~ /^[[:space:]]*push[[:space:]]+bc$$/ { if (s == 3) s = 4; next } $$0 ~ /^[[:space:]]*ret$$/ { if (s == 4) found = 1 } END { exit !found }' "$$d/g.lst" || { echo "callee epilogue missing arg pops"; cat "$$d/g.lst"; exit 1; }; \
	build "$(CURDIR)/implconv_fast.c"; \
	need "changes the calling convention"; \
	forbid "Cannot define function"; \
	tick fast; \
	asmof "$(CURDIR)/implconv_fast.c"; \
	gbody "$$d/cell.asm" > "$$d/g.lst"; \
	has "Function g flags 0x00000208 __smallc __z88dk_fastcall"; \
	build "$(CURDIR)/implconv_omit.c"; \
	forbid "calling convention"; \
	tick omit; \
	build "$(CURDIR)/implconv_conflict.c"; \
	need "the declaration is used"; \
	tick conflict; \
	build "$(CURDIR)/implconv_proto.c"; \
	need "Declaration of"; \
	need "changes the calling convention"; \
	forbid "Definition of"; \
	tick proto; \
	build "$(CURDIR)/implconv_reproto.c"; \
	need "the earlier declaration is used"; \
	tick reproto; \
	build "$(CURDIR)/implconv_faststrip.c"; \
	need "Cannot define function"; \
	need "more than 1 argument"; \
	tick faststrip; \
	asmof "$(CURDIR)/implconv_faststrip.c"; \
	gbody "$$d/cell.asm" > "$$d/g.lst"; \
	has "Function g flags 0x00000000 __stdc"; \
	if grep -F "__z88dk_fastcall" "$$d/g.lst" >/dev/null; then echo "fastcall bit was not cleared"; exit 1; fi; \
	build "$(CURDIR)/implconv_leadfast.c"; \
	need "the declaration is used"; \
	forbid "Cannot define function"; \
	tick leadfast; \
	asmof "$(CURDIR)/implconv_leadfast.c"; \
	gbody "$$d/cell.asm" > "$$d/g.lst"; \
	has "Function g flags 0x00000000 __stdc"; \
	if grep -F "__z88dk_fastcall" "$$d/g.lst" >/dev/null; then echo "definition fastcall bit leaked"; exit 1; fi; \
	build "$(CURDIR)/implconv_leadcallee.c"; \
	need "the declaration is used"; \
	tick leadcallee; \
	asmof "$(CURDIR)/implconv_leadcallee.c"; \
	gbody "$$d/cell.asm" > "$$d/g.lst"; \
	has "Function g flags 0x00000000 __stdc"; \
	if grep -F "__z88dk_callee" "$$d/g.lst" >/dev/null; then echo "definition callee bit leaked"; exit 1; fi; \
	build "$(CURDIR)/implconv_leadsdcc.c"; \
	need "the declaration is used"; \
	tick leadsdcc; \
	asmof "$(CURDIR)/implconv_leadsdcc.c"; \
	gbody "$$d/cell.asm" > "$$d/g.lst"; \
	has "Function g flags 0x00000000 __stdc"; \
	if grep -F "__z88dk_sdccdecl" "$$d/g.lst" >/dev/null; then echo "definition sdccdecl bit leaked"; exit 1; fi; \
	build "$(CURDIR)/implconv_leadproto.c"; \
	need "the earlier declaration is used"; \
	tick leadproto; \
	asmof "$(CURDIR)/implconv_leadproto.c"; \
	gbody "$$d/cell.asm" > "$$d/g.lst"; \
	has "Function g flags 0x00000200 __smallc"; \
	if grep -F "__z88dk_fastcall" "$$d/g.lst" >/dev/null; then echo "leading second prototype adopted fastcall"; exit 1; fi; \
	build "$(CURDIR)/implconv_leadadopt.c"; \
	need "changes the calling convention"; \
	forbid "Definition of"; \
	tick leadadopt; \
	asmof "$(CURDIR)/implconv_leadadopt.c"; \
	gbody "$$d/cell.asm" > "$$d/g.lst"; \
	has "Function g flags 0x00000208 __smallc __z88dk_fastcall"; \
	build "$(CURDIR)/implconv_extern.c"; \
	need "this declaration is used"; \
	tick extern; \
	asmof "$(CURDIR)/implconv_extern.c"; \
	gbody "$$d/cell.asm" > "$$d/g.lst"; \
	has "Function g flags 0x00000200 __smallc"; \
	build "$(CURDIR)/implconv_leadagree.c"; \
	forbid "calling convention"; \
	tick leadagree; \
	build "$(CURDIR)/implconv_leadquiet.c"; \
	forbid "calling convention"; \
	tick leadquiet; \
	asmof "$(CURDIR)/implconv_leadquiet.c"; \
	grep -F "Function g flags 0x00000100 __stdc __z88dk_saveframe" "$$d/cell.asm" >/dev/null || { echo "saveframe flag dropped"; cat "$$d/cell.asm"; exit 1; }; \
	grep -F "Function h flags 0x00000080 __stdc" "$$d/cell.asm" >/dev/null || { echo "library flag dropped"; cat "$$d/cell.asm"; exit 1; }; \
	build "$(CURDIR)/implconv_twloc.c"; \
	need "the earlier declaration is used"; \
	grep -F 'implconv_twloc.c":14; the earlier declaration is used' "$$d/cc.log" >/dev/null || { echo "prototype warning does not cite the definition"; cat "$$d/cc.log"; exit 1; }; \
	tick twloc; \
	rm -f "$$d/t.bin" "$$d/cc.log"; \
	( cd "$$d" && zcc +test -vn -compiler=sccz80 -o t.bin "$(CURDIR)/implconv_retmis.c" >cc.log 2>&1 ) || true; \
	need "does not match declaration"; \
	forbid "calling convention"; \
	build "$(CURDIR)/implconv_ordinary.c"; \
	forbid "calling convention"; \
	tick ordinary; \
	rm -f "$$d/ordinary.asm" "$$d/a.log"; \
	( cd "$$d" && zcc +test -vn -compiler=sccz80 -O0 -a -o ordinary.asm "$(CURDIR)/implconv_ordinary.c" >a.log 2>&1 ); \
	norm "$$d/ordinary.asm" > "$$d/norm.asm"; \
	diff -u "$(CURDIR)/implconv_ordinary.golden" "$$d/norm.asm"
