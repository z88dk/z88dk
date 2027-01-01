# long_ir is the 80cc regression suite — the tests encode 80cc's IR and
# lowering behaviour, and sccz80 is not expected to pass them. Claim the
# default before make.config's `COMPILER ?= sccz80`, so a bare `make` here
# tests the compiler these tests are about. An explicit COMPILER= on the
# command line still wins.
COMPILER ?= 80cc

include ../make.config

# Each token pins its own frame mode (std = sp, _fp = fp); an inherited FPFLAG
# from make.config must not override the other mode's rows.
FPFLAG =

# $(SOURCES) is the framework (test.c) from make.config. Each suite .c
# has its own main(), so build one binary per suite rather than globbing
# every *.c into a single binary (two mains would collide; long_ir.c is
# also already at the MSX 64K ceiling).
# -lmath16 covers _Float16. There is no default math48.
# -lm (math32) is the general library. A +test recipe links -lm.
# --math-mbf32 stays on the f32wide_mbf and fabsin_mbf rows.
# A 6-byte acc-tier double on z80 uses --genmath. genmath has no z180 or
# kc160 product (undocumented ixh/ixl); those rows keep the ROM library
# already named on the recipe. --math48 stays where the test calls the
# math48 f48 helpers (l_f48_f16tof).
CFLAGS +=  -DNO_LOG_RUNNING -DNO_LOG_PASSED -lmath16

fp_promote.bin fp_to_int.bin irgaps.bin callcleanup.bin \
fp_promote_fp.bin fp_to_int_fp.bin irgaps_fp.bin: CFLAGS += --genmath

# float tests: z80 rows use the ROM genmath above, the rest link math32
accintcomp.bin accintcomp_fp.bin crossprodf_8080.bin crossprodf_gbz80.bin \
f32wide_8080.bin f32wide_gbz80.bin fabsin_8080.bin fabsin_gbz80.bin \
irgaps_8080.bin irgaps_8085.bin irgaps_gbz80.bin callcleanup_fp.bin \
callcleanup_8080.bin callcleanup_8085.bin callcleanup_gbz80.bin: CFLAGS += -lm

test.bin test_fp.bin faslot.bin faslot_fp.bin unionmem.bin unionmem_fp.bin \
crossprodf.bin crossprodf_fp.bin \
spflipsize.bin spflipsize_fp.bin spflipticks_fp.bin spflipticks_off_fp.bin \
spflipticks_z180_fp.bin spflipticks_ez80_fp.bin spflipticks_kc160_fp.bin \
spflipticks_r2ka_fp.bin spflipticks_r4k_fp.bin spflipticks_r6k_fp.bin \
spflipticks_r800_fp.bin: CFLAGS += -lm

# fnptr-dispatch thunks (l_jpix/l_jpiy), linked explicitly until they live in
# the lib — needed by fastcall AND __sdcccall(1) function-pointer calls.
# Per-CPU rules: `$(call longir,TEST,TOKENS[,CFLAGS[,PREREQS]])` builds PREREQS (default TEST.c)
# into one binary per token and adds each to `all`. Tokens: std (z80 sp-mode, pinned with
# -fomit-frame-pointer because 80cc now defaults to the IX frame), a CPU (8080 gbz80 r2ka ...),
# and <cpu>_fp or fp for the -fframe-pointer build (the default on CPUs with IX), which only
# exists where there is an IX/IY frame.
# CFLAGS are extra compiler flags for those binaries. A token names a recipe LR_<token>.
# Rules that run their own checks (fuzzp, widestep_calls ...) stay written out below.

# The asm checks below read the -S output as text. On Windows (msys2) it has
# CRLF line ends, and a check flattened with `tr` or anchored with `$` never
# matched (tosbound_asm.ok). Strip the CRs where the file is made.
ASM_LF = && tr -d '\r' < $@ > $@.lf && mv -f $@.lf $@

define LR_std
$(call compile,-Cc-fomit-frame-pointer $(LRX))
$(runtest)
endef
define LR_std_fp
$(call compile,-Cc-fframe-pointer $(LRX))
$(runtest)
endef
define LR_8080
$(call compile_8080,$(LRX))
$(runtest_8080)
endef
define LR_8085
$(call compile_8085,$(LRX))
$(runtest_8085)
endef
define LR_gbz80
$(call compile_gbz80,$(LRX))
$(runtest_gbz80)
endef
define LR_vm1
$(call compile_vm1,$(LRX))
$(runtest_vm1)
endef
define LR_z180
$(call compile_z180,$(LRX))
$(runtest_z180)
endef
define LR_z180_fp
$(call compile_z180,-Cc-fframe-pointer $(LRX))
$(runtest_z180)
endef
define LR_ez80
$(call compile_ez80_z80,$(LRX))
$(runtest_ez80_z80)
endef
define LR_ez80_fp
$(call compile_ez80_z80,-Cc-fframe-pointer $(LRX))
$(runtest_ez80_z80)
endef
define LR_r2ka
$(call compile_r2ka,$(LRX))
$(runtest_r2ka)
endef
define LR_r2ka_fp
$(call compile_r2ka,-Cc-fframe-pointer $(LRX))
$(runtest_r2ka)
endef
define LR_r4k
$(call compile_r4k,$(LRX))
$(runtest_r4k)
endef
define LR_r4k_fp
$(call compile_r4k,-Cc-fframe-pointer $(LRX))
$(runtest_r4k)
endef
define LR_r6k
$(call compile_r6k,$(LRX))
$(runtest_r6k)
endef
define LR_r6k_fp
$(call compile_r6k,-Cc-fframe-pointer $(LRX))
$(runtest_r6k)
endef
define LR_kc160
$(call compile_kc160,$(LRX))
$(runtest_kc160)
endef
define LR_kc160_fp
$(call compile_kc160,-Cc-fframe-pointer $(LRX))
$(runtest_kc160)
endef
define LR_z80n
$(call compile_z80n,$(LRX))
$(runtest_z80n)
endef
define LR_z80n_fp
$(call compile_z80n,-Cc-fframe-pointer $(LRX))
$(runtest_z80n)
endef
define LR_r800
$(call compile_r800,$(LRX))
$(runtest_r800)
endef
define LR_r800_fp
$(call compile_r800,-Cc-fframe-pointer $(LRX))
$(runtest_r800)
endef
JPTH = ../../../libsrc/l/sccz80/9-common/l_jpix.asm ../../../libsrc/l/sccz80/9-common/l_jpiy.asm
LR_fp = $(LR_std_fp)

define longir_rule
$(1)$(if $(filter std,$(2)),,_$(2)).bin: $$(SOURCES) $(if $(4),$(4),$(1).c)
	$$(LR_$(2))
$(1)$(if $(filter std,$(2)),,_$(2)).bin: LRX := $(3)
all: $(1)$(if $(filter std,$(2)),,_$(2)).bin
endef
longir = $(foreach s,$(2),$(eval $(call longir_rule,$(1),$(s),$(3),$(4))))

.DEFAULT_GOAL := all

$(call longir,triploops,std fp)
all:	triploops_trips.bin
all:	chaseflip_ez80_fp.bin
$(call longir,sumloop,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,sumloop,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,ivsr_poststep,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,ivsr_poststep,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,ivnarrow_exits,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,ivnarrow_exits,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,ivnarrow_store,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,ivnarrow_store,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,looprot,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,looprot,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,idxhome_read,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,idxhome_read,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,idxlong_load,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,idxlong_load,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,longsub_stale,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,longsub_stale,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,bigframe,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,bigframe,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,cntloop,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,cntloop,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,seqloops,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,seqloops,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,shiftloop,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,shiftloop,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp,-lm)
$(call longir,maskstore,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,maskstore,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp,-lm)
$(call longir,narrowop,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,narrowop,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp,-lm)
$(call longir,spillparity,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,spillparity,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp,-lm)
$(call longir,shl8mask,std fp 8080 8085 gbz80 r4k z180 ez80 z80n)
$(call longir,shl8mask,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,kernighan,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,kernighan,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp,-lm)
$(call longir,ivsrinit,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,ivsrinit,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp,-lm)
$(call longir,arrdecay,std fp 8080 8085 gbz80 r4k z180 ez80 z80n)
$(call longir,arrdecay,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,bytehomeoff,std fp 8080 8085 gbz80 r4k z180 ez80 z80n)
$(call longir,bytehomeoff,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,bytecrc,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,bytecrc,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,ptrloop,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,ptrloop,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,directld,std fp 8080 8085 gbz80 r4k z180 ez80 z80n)
$(call longir,directld,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,rabsub,std,-lm)
$(call longir,rabsub,r2ka r4k r2ka_fp r4k_fp)
all:	rabsub_asm.bin
$(call longir,jrtight,std,-lm)
$(call longir,jrtight,r2ka ez80 kc160 r2ka_fp ez80_fp kc160_fp)
all:	jrtight_asm.bin
$(call longir,smod,std,-lm)
$(call longir,smod,8080 gbz80 r2ka ez80 kc160 8085 fp r2ka_fp ez80_fp kc160_fp)
$(call longir,blockfn,std,-lm)
$(call longir,blockfn,8080 gbz80 r2ka ez80 8085 fp r2ka_fp ez80_fp)
$(call longir,accintcomp,std fp,-lm)
$(call longir,bigframe,std fp,-lm)
$(call longir,bigframe,8080 r2ka ez80 gbz80 r2ka_fp ez80_fp)
$(call longir,bytearg,std fp,-lm)
$(call longir,bytearg,8080 r2ka ez80 gbz80 r2ka_fp ez80_fp)
$(call longir,bytearg_off,std,-Cc--opt-disable=arg-widen,bytearg.c)
all:	bytearg_fp_off.bin
$(call longir,ivstep,std fp,-lm)
$(call longir,ivstep,8080 r2ka ez80 gbz80 z180 r2ka_fp ez80_fp z180_fp)
$(call longir,farptr,std 8080 8085 gbz80 r2ka r4k ez80 z180 z80n kc160 fp r2ka_fp r4k_fp ez80_fp z180_fp z80n_fp kc160_fp)
$(call longir,farlp,std fp,-lmath16)
$(call longir,farlp,r2ka r4k z80n r2ka_fp r4k_fp z80n_fp)
$(call longir,complement,std fp z80n z180 ez80 8080 z80n_fp z180_fp ez80_fp)
all:	f16lit.bin
$(call longir,f16lit,fp,-lmath16)
$(call longir,f16lit,z80n z180 ez80 8080 8085 gbz80 r2ka kc160 z80n_fp z180_fp ez80_fp r2ka_fp kc160_fp,--math16)
$(call longir,ternary,std fp z80n z180 ez80 8080 z80n_fp z180_fp ez80_fp)
$(call longir,iytemp,std fp z80n z180 ez80 8080 z80n_fp z180_fp ez80_fp)
$(call longir,joinacc,std fp z80n 8080 gbz80 r2ka z80n_fp r2ka_fp)
$(call longir,joinacc_reserve_iy,std fp,--reserve-regs-iy,joinacc.c)
all:	joinacc_asm.bin
$(call longir,longasr,std fp,-lm)
$(call longir,longasr,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,crcloop,std fp,-lm)
$(call longir,crcloop,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,zxfold,std fp,-lm)
$(call longir,zxfold,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)

$(call longir,stepaddr,std fp z80n 8080 gbz80 vm1 r2ka ez80 8085 kc160 z180 r4k r6k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)

$(call longir,zxconst,std fp z80n,-lm)
$(call longir,zxconst,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
all:	printfputs.bin
all:	printfputs_asm.bin
all:	printfonly_asm.bin
all:	printfmixed_asm.bin
$(call longir,callcleanup,std)
$(call longir,callcleanup,fp 8080 8085 gbz80,-lm)
$(call longir,callcleanup_keep,std,-Cc--opt-disable=call-sp-cleanup -lm,callcleanup.c)
$(call longir,callcleanup_nometa,std,-Cc--opt-disable=bc-call-meta -Cc--opt-disable=dehl-stash-dead -lm,callcleanup.c)
$(call longir,bytestore,std fp,-lm)
$(call longir,bytestore,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,longcmp,std fp,-lm)
$(call longir,longcmp,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,longaddk,std fp,-lm)
$(call longir,longaddk,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,stepcmp,std fp,-lm)
$(call longir,stepcmp,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,tripone,std fp,-lm)
$(call longir,tripone,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,cdcount,std fp,-lm)
$(call longir,cdcount,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,stepparam,std fp,-lm)
$(call longir,stepparam,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,poststore,std fp,-lm)
$(call longir,poststore,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,bytemask,std fp,-lm)
$(call longir,bytemask,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,cmpminus1,std fp,-lm)
$(call longir,cmpminus1,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,cmpwiden,std fp,-lm)
$(call longir,cmpwiden,8080 8085 gbz80 vm1,-lm)
$(call longir,argpop,std fp,-lm)
$(call longir,argpop,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,constcall,std fp,-lm)
$(call longir,constcall,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
all:	stkbase_asm.bin deptr_lea_asm.bin deptr_lea_gbvm_asm.ok narrowop_r2ka_asm.ok shiftloop_asm.bin shiftloop_sp_asm.bin kernighan_asm.bin kernighan_sp_asm.bin ivsrinit_asm.bin
$(call longir,deptr_lea,std fp,-lm)
$(call longir,deptr_lea,8080 gbz80 vm1 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,stkbase,std fp,-lm)
$(call longir,stkbase,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,globaladd,std fp,-lm)
$(call longir,globaladd,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,mulconst,std fp,-lm)
$(call longir,mulconst,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,condvalue,std fp,-lm)
$(call longir,condvalue,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,idx2param,std fp,-lm)
$(call longir,idx2param,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,idx2fnptr,std fp,-lm)
$(call longir,idx2fnptr,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
# sp-mode z80: a plain fnptr call does not use IX, so the struct pointer can home there.
idx2fnptr_asm.asm: idx2fnptr.c
	zcc +test -vn -compiler=80cc -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
idx2fnptr_asm.ok: idx2fnptr_asm.asm
	@awk '/^\._step_indirect$$/{p=1;next} /^\._/{p=0} p' $< | grep -q '(ix+' || { echo "step_indirect does not home its struct pointer in IX"; exit 1; }
	@touch $@
all: idx2fnptr_asm.ok
$(call longir,idxcopy,std fp,-lm)
$(call longir,idxcopy,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
# z80: an IY home read into DE is `ld de,iy` (z80asm picks the two-half form on the CPUs that have
# it); the code-size build keeps the shorter push/pop.
idxcopy_asm.asm: idxcopy.c
	zcc +test -vn -compiler=80cc -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
idxcopy_size_asm.asm: idxcopy.c
	zcc +test -vn -compiler=80cc -Cc-fomit-frame-pointer -Cc--opt-code-size -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
idxcopy_asm.ok: idxcopy_asm.asm idxcopy_size_asm.asm
	@grep -qE '^[[:space:]]+ld[[:space:]]+(de|bc),iy' idxcopy_asm.asm || { echo "idxcopy: no ld de,iy / ld bc,iy"; exit 1; }
	@! grep -qE '^[[:space:]]+ld[[:space:]]+(de|bc),iy' idxcopy_size_asm.asm || { echo "idxcopy: code-size build uses ld de,iy"; exit 1; }
	@touch $@
all: idxcopy_asm.ok
$(call longir,densify,std fp,-lm)
$(call longir,densify,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,foldshift,std fp,-lm)
$(call longir,foldshift,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,foldshift_dbg,std,-debug -lm,foldshift.c)
$(call longir,countborrow,std fp)
$(call longir,countborrow,gbz80,-lm)
$(call longir,strremat,std fp)
$(call longir,strremat,8080 gbz80,-lm)
$(call longir,fnptrdead,std fp)
$(call longir,fnptrdead,8080 gbz80,-lm)
$(call longir,argcf,std fp)
$(call longir,argcf,8080 gbz80,-lm)
$(call longir,jpnext,std fp)
$(call longir,jpnext,8080 gbz80,-lm)
$(call longir,ixind,std,,ixind.c $(JPTH))
$(call longir,bchand,std fp)
$(call longir,bchand,8080 gbz80,-lm)
$(call longir,constcond,std fp)
$(call longir,constcond,8080 gbz80,-lm)
$(call longir,bytecmprr,std fp r2ka z180 r2ka_fp z180_fp)
$(call longir,bytecmprr,8080 gbz80,-lm)
$(call longir,ldirect,std fp r2ka z180 r2ka_fp z180_fp)
$(call longir,ldirect,8080 gbz80,-lm)
$(call longir,scmp,std fp r2ka z180 r2ka_fp z180_fp)
$(call longir,scmp,8080 gbz80,-lm)
$(call longir,bytearith,std fp r2ka z180 r2ka_fp z180_fp)
$(call longir,bytearith,8080 gbz80,-lm)
$(call longir,joincarry,std fp r2ka z180 r2ka_fp z180_fp)
$(call longir,joincarry,8080 gbz80,-lm)
$(call longir,stchain,std fp r2ka z180 r2ka_fp z180_fp)
$(call longir,stchain,8080 gbz80,-lm)
$(call longir,treewalk,std fp r2ka z180 r2ka_fp z180_fp)
$(call longir,treewalk,8080 gbz80,-lm)
$(call longir,slot0veto,std fp r2ka z180 r2ka_fp z180_fp)
$(call longir,slot0veto,8080 8085 gbz80,-lm)
$(call longir,slot0veto,ez80 ez80_fp)
$(call longir,homeexitdead,gbz80,-lm)
all:	homeexitdead_gbz80_keep.bin
all:	derefcmp_bcstep.bin derefcmp_bcstep_8080.bin
$(call longir,directwiden,std fp)
$(call longir,directwiden,z80n r800,-lm)
all:	directwiden_ez80_z80.bin
$(call longir,widestep,std fp 8085 r2ka r2ka_fp)
$(call longir,widestep,8080 gbz80,-lm)
all:	widestep_calls.bin
$(call longir,poolremat,std fp gbz80 8080)
$(call longir,poolremat,8085,-lm)
$(call longir,deaddereload,std fp gbz80)
$(call longir,xorflipconst,std fp gbz80 8080 vm1)
$(call longir,xorflipchain,std fp gbz80 8080)
$(call longir,gbwordmem,std fp 8080 gbz80,-lm)
all:	gbwordmem_gbz80_keep.bin
$(call longir,ivsrsup,std fp gbz80 8080 8085 vm1 ez80 ez80_fp,-lm)
all:	ivsrsup_8080_rckeep.bin
$(call longir,hlmemcarry,std fp gbz80 8080 8085,-lm)
all:	hlmemcarry_gbz80_keep.bin
$(call longir,decallasm,std fp gbz80 8080 8085,-lm)
$(call longir,decallasm_keep,std,-Cc--opt-disable=de-call-asm -lm,decallasm.c)
all:	decallasm_8085_keep.bin
$(call longir,switchchain,std fp gbz80 8080 8085 r4k,-lm)
$(call longir,switchchain_keep,std,-Cc--opt-disable=switch-chain -lm,switchchain.c)
$(call longir,switchtable,std fp gbz80 8080 8085 vm1 z180 z180_fp ez80 ez80_fp r2ka r2ka_fp r4k r4k_fp r6k r6k_fp kc160 kc160_fp z80n z80n_fp r800,-lm)
$(call longir,switchtable_keep,std,-Cc--opt-disable=switch-table -lm,switchtable.c)
$(call longir,jtread,std fp 8080 8085)
$(call longir,jtread_sz,std 8080 8085,--opt-code-size,jtread.c)
$(call longir,jtread_O1,std 8080 8085,-O1,jtread.c)
$(call longir,jtread_O2,std 8080 8085,-O2,jtread.c)
$(call longir,jtread_O3,std 8080 8085,-O3,jtread.c)
$(call longir,jtread_ms,std 8080 8085,-O2 --opt-code-size,jtread.c)
$(call longir,jtread_spd,fp,-O2,jtread.c)
$(call longir,jtread_agg,fp,-O3,jtread.c)
$(call longir,exitdst,std fp 8080 8085)
$(call longir,exitdst_sz,std 8080 8085,--opt-code-size,exitdst.c)
$(call longir,exitdst_O1,std 8080 8085,-O1,exitdst.c)
$(call longir,exitdst_O2,std 8080 8085,-O2,exitdst.c)
$(call longir,exitdst_O3,std 8080 8085,-O3,exitdst.c)
$(call longir,exitdst_ms,std 8080 8085,-O2 --opt-code-size,exitdst.c)
$(call longir,exitdst_spd,fp,-O2,exitdst.c)
$(call longir,exitdst_agg,fp,-O3,exitdst.c)
$(call longir,serialout,std fp 8080 8085)
$(call longir,serialout_sz,std 8080 8085,--opt-code-size,serialout.c)
$(call longir,serialout_O1,std 8080 8085,-O1,serialout.c)
$(call longir,serialout_O2,std 8080 8085,-O2,serialout.c)
$(call longir,serialout_O3,std 8080 8085,-O3,serialout.c)
$(call longir,serialout_ms,std 8080 8085,-O2 --opt-code-size,serialout.c)
$(call longir,serialout_spd,fp,-O2,serialout.c)
$(call longir,serialout_agg,fp,-O3,serialout.c)

# [switch-table] The result checks above pass with the optimisation off as well, so count
# what the code generator emitted for switchtable.c: 11 of its 13 switches are indexed
# tables, and the 2 that are too wide or too sparse (wide, far) still call l_case. With the
# opt-out all 13 call l_case. A change to the size rule moves these counts; change them with it.
switchtable_z80.asm: switchtable.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@

switchtable_8080.asm: switchtable.c
	zcc +test -vn -clib=8080 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@

switchtable_gbz80.asm: switchtable.c
	zcc +test -vn -clib=gbz80 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@

switchtable_r4k.asm: switchtable.c
	zcc +test -vn -clib=rabbit4k -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@

switchtable_keep_z80.asm: switchtable.c
	zcc +test -vn -compiler=80cc -Cc--opt-disable=switch-table -I$(FRAMEWORK_DIR) -S $< -o $@

switchtable_z80.ok switchtable_8080.ok switchtable_gbz80.ok switchtable_r4k.ok: %.ok: %.asm
	@test $$(grep -c -E '^L_f[0-9]+_jt_[0-9]+:' $<) -eq 11 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: $< does not have 11 table dispatches $(RESET)" ; exit 1; }
	@test $$(grep -c -E 'call[[:space:]]+l_case' $<) -eq 2 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: $< does not have 2 l_case calls $(RESET)" ; exit 1; }
	@touch $@

switchtable_keep_z80.ok: switchtable_keep_z80.asm
	@test $$(grep -c -E '^L_f[0-9]+_jt_[0-9]+:' $<) -eq 0 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: $< has a table dispatch with switch-table off $(RESET)" ; exit 1; }
	@test $$(grep -c -E 'call[[:space:]]+l_case' $<) -eq 13 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: $< does not have 13 l_case calls $(RESET)" ; exit 1; }
	@touch $@

all:	switchtable_z80.ok switchtable_8080.ok switchtable_gbz80.ok switchtable_r4k.ok switchtable_keep_z80.ok
$(call longir,gbstorea,std gbz80 8080,-lm)
all:	gbstorea_gbz80_keep.bin
$(call longir,hlconst,std fp gbz80 8080 8085 r4k,-lm)
$(call longir,hlconst_keep,std,-Cc--opt-disable=hl-const-reuse -lm,hlconst.c)
$(call longir,hcallstash,std,-lm)
all:	hcallstash_8085.bin hcallstash_8080.bin
all:	mathstash_8085.bin
$(call longir,dsubbc,std fp 8085 8080,-lm)
all:	dsubbc_8085_keep.bin
$(call longir,gbsmallframe,std fp gbz80,-lm)
all:	gbsmallframe_gbz80_keep.bin
$(call longir,lcallflags,std fp 8080 8085 gbz80,-lm)
all:	lcallflags_8085_keep.bin
$(call longir,ldafwd,std fp)
$(call longir,ldafwd,8080 gbz80,-lm)
$(call longir,bcsavearg,std fp)
$(call longir,bcsavearg,8080 gbz80,-lm)
$(call longir,mulpp,std fp)
$(call longir,mulpp,8080 gbz80,-lm)
$(call longir,cseebb,std fp)
$(call longir,cseebb,8080 gbz80,-lm)
$(call longir,incmemcall,std fp)
$(call longir,brknown,std fp)
$(call longir,brknown,8080 gbz80,-lm)
$(call longir,cmpdiamond,std fp)
$(call longir,cmpdiamond,8080 gbz80,-lm)
$(call longir,cmpbyte,std fp)
$(call longir,cmpbyte,8080 gbz80,-lm)
$(call longir,stbytehl,std fp)
$(call longir,stbytehl,8080 gbz80,-lm)
$(call longir,slot0fp,std fp)
$(call longir,slot0fp,8080 gbz80,-lm)
$(call longir,spflipsize,std fp,--opt-code-size)
$(call longir,spflipticks,fp,,spflipsize.c)
$(call longir,spflipticks_off,fp,-Cc--opt-disable=sp-flip-ticks,spflipsize.c)
$(call longir,spflipticks,z180_fp ez80_fp kc160_fp r2ka_fp r4k_fp r6k_fp r800_fp,-DNO_FAR_FLOAT,spflipsize.c)

$(call longir,test,std fp,,long_ir.c)
$(call longir,test,gbz80 8080 8085,-lm,long_ir.c)
$(call longir,irgaps,std fp)
$(call longir,irgaps,gbz80 8080 8085,-lm)
$(call longir,structval,std r6k r2ka r4k fp r6k_fp r2ka_fp r4k_fp)
$(call longir,structval,gbz80 8080 8085,-lm)
$(call longir,structret,std r6k r2ka r4k fp r6k_fp r2ka_fp r4k_fp)
$(call longir,structret,gbz80 8080 8085,-lm)
$(call longir,inline,std r6k r2ka r4k fp r6k_fp r2ka_fp r4k_fp)
$(call longir,inline,gbz80 8080 8085,-lm)
inline_asm.asm: inline.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
inline_asm.ok: inline_asm.asm
	@if grep -qE 'call[[:space:]]+_arr_' $<; then echo "array argument: call not inlined"; exit 1; fi
	@touch $@
all: inline_asm.ok
$(call longir,loopblock,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp ez80 z80n z180 kc160 kc160_fp gbz80 8080 8085,-lm)
# The blk_* loops become block operations (no backward branch is left), keep_* stay loops.
loopblock_asm.asm: loopblock.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
loopblock_asm.ok: loopblock_asm.asm
	@awk '/^\._/{f=substr($$1,3)} /^\.?L_f[0-9]+_bb_[0-9]+/{l=$$1; sub(/^\./,"",l); sub(/:$$/,"",l); seen[f" "l]=1} /^\t(jp|jr|djnz)/{t=$$NF; sub(/^.*,/,"",t); if ((f" "t) in seen) loop[f]=1} END{n=split("blk_row blk_copy blk_copy2 blk_copy256 blk_copy512 blk_fill blk_zero blk_char_index",b," "); for(i=1;i<=n;i++) if (b[i] in loop) {print b[i]" kept its loop"; e=1} n=split("keep_index_value keep_changed_byte keep_global_pointer keep_volatile keep_first_byte keep_two_stores",k," "); for(i=1;i<=n;i++) if (!(k[i] in loop)) {print k[i]" lost its loop"; e=1} exit e}' $<
	@touch $@
all: loopblock_asm.ok
loopblock_8080_asm.asm: loopblock.c
	zcc +test -vn -compiler=80cc -clib=8080 -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
loopblock_8080_asm.ok: loopblock_8080_asm.asm
	@if grep -qE '[[:space:]](ldir|__z80asm__ldir)' $<; then echo "8080: ldir in a block op"; exit 1; fi
	@grep -q 'block_loop' $< || { echo "8080: no inline block loop"; exit 1; }
	@touch $@
all: loopblock_8080_asm.ok
$(call longir,countz,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp ez80 z80n z180 kc160 kc160_fp gbz80 8080 8085,-lm)
# In mix4 and mixi the branch follows the counter's `dec` at once: no reload, no `or a`.
countz_asm.asm: countz.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
countz_asm.ok: countz_asm.asm
	@awk '/^\._/{f=substr($$1,3)} (f=="mix4"||f=="mixi") && /^\tdec\t(\(|[bcde]$$)/{getline; if ($$0 ~ /^\t(jr|jp)\tnz,/) ok[f]=1} END{if(!ok["mix4"]){print "mix4: counter reloaded after its dec"; e=1} if(!ok["mixi"]){print "mixi: no countdown"; e=1} exit e}' $<
	@touch $@
all: countz_asm.ok
# fnptrcall: `(*pp)(x)`, two indirect calls in one expression, signed char arguments
$(call longir,fnptrcall,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp ez80 z80n z180 kc160 kc160_fp gbz80 8080 8085,-lm)
$(call longir,divcounter,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp ez80 z80n z180 kc160 kc160_fp gbz80 8080 8085,-lm)
# The counter is known not to be negative, so halves divides it with no sign test.
divcounter_asm.asm: divcounter.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
divcounter_asm.ok: divcounter_asm.asm
	@awk '/^\._/{f=substr($$1,3)} f=="halves" && /^\trla/{bad=1} f=="halves" && /^\tsra\t/{div=1} END{if(bad){print "halves: rounding bias left in"; exit 1} if(!div){print "halves: no shift seen"; exit 1}}' $<
	@touch $@
all: divcounter_asm.ok
$(call longir,homedemote,std r6k r2ka r4k fp r6k_fp r2ka_fp r4k_fp)
$(call longir,homedemote,gbz80 8080 8085,-lm)
$(call longir,bcrange,std r6k r2ka r4k fp r6k_fp r2ka_fp r4k_fp)
$(call longir,bcrange,gbz80 8080 8085,-lm)
$(call longir,widememstore,std r6k r2ka r4k fp r6k_fp r2ka_fp r4k_fp)
$(call longir,widememstore,gbz80 8080 8085,-lm)
$(call longir,poststorek,std r6k r2ka r4k fp r6k_fp r2ka_fp r4k_fp)
$(call longir,poststorek,gbz80 8080 8085,-lm)
$(call longir,iychain,std r6k r2ka r4k fp r6k_fp r2ka_fp r4k_fp)
$(call longir,iychain,gbz80 8080 8085,-lm)
$(call longir,f32sq,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,fileasm,std r6k r2ka r4k fp r6k_fp r2ka_fp r4k_fp)
$(call longir,fileasm,gbz80 8080 8085,-lm)
$(call longir,deadloop,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
all: deadloop_asm.ok
deadloop_asm.asm: deadloop.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
deadloop_asm.ok: deadloop_asm.asm
	@for f in dead_empty dead_nested dead_sum dead_const dead_while dead_nest_const; do \
	  n=$$(awk -v f="._$$f" '$$0 == f {p=1; next} p && /^\._/ {p=0} p' $< | grep -cE '^[[:space:]]+(jr|jp|djnz)[[:space:]]' || true); \
	  test $$n -eq 0 || { echo "$$f still has a loop"; exit 1; }; done
	@for f in kept_used kept_sum kept_store kept_array kept_call kept_volatile kept_vsink kept_spin; do \
	  n=$$(awk -v f="._$$f" '$$0 == f {p=1; next} p && /^\._/ {p=0} p' $< | grep -cE '^[[:space:]]+(jr|jp|djnz)[[:space:]]' || true); \
	  test $$n -ge 1 || { echo "$$f lost its loop"; exit 1; }; done
	@test $$(awk -v f="._dead_nest_const" '$$0 == f {p=1; next} p && /^\._/ {p=0} p' $< | grep -cE '^[[:space:]]+ld[[:space:]]' || true) -eq 1 || { echo "dead_nest_const keeps a dead load"; exit 1; }
	@touch $@
$(call longir,tosswap,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# On a CPU with no index registers `fib` has no address arithmetic in its step: with
# the word DE home it is pop hl; push de; add hl,de; ex de,hl (tos-swap), and with both
# words in the frame it is pop hl; pop de; push hl; add hl,de; push hl (tos-pair).
tosswap_pair.asm: tosswap.c
	zcc +test -vn -clib=8080 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@
tosswap_pair.ok: tosswap_pair.asm
	@awk -v f="._fib" '$$0 == f {p=1; next} p && /^\._/ {p=0} p' $< | tr -s '\t\n ' ' ' | tee /dev/null | grep -qE 'pop hl pop de push hl add hl,de push hl|pop hl push de add hl,de ex de,hl' || { echo "fib lost its pop/push step"; exit 1; }
	@touch $@
all: tosswap_pair.ok
tosswap_off.bin: $(SOURCES) tosswap.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=tos-swap -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: tosswap_off.bin
$(call longir,tosbound,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# The loop test reads its bound with pop hl; push hl, then subtracts through HL; where nothing else
# in the loop writes HL the bound is loaded once, before the loop (hl-pin).
tosbound_asm.asm: tosbound.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
tosbound_asm.ok: tosbound_asm.asm
	@tr -s '\t\n ' ' ' < $< | grep -qE 'pop hl push hl ld a,c sub l ld a,b sbc a,h' || { echo "no pop/push bound compare"; exit 1; }
	@tr -s '\t\n ' ' ' < $< | grep -qE 'bb_[0-9]+: ld a,c sub l ld a,b sbc a,h' || { echo "no HL-resident bound compare"; exit 1; }
	@touch $@
all: tosbound_asm.ok
$(call longir,hlpinflip,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,fnptrbyte,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,fnptrargs,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,spaddrofs,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# The offset is part of the stack-address load, not stepped on after it.
spaddrofs_asm.asm: spaddrofs.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
spaddrofs_asm.ok: spaddrofs_asm.asm
	@tr -s '\t\n ' ' ' < $< | grep -qE 'add hl,sp (inc hl|dec hl|ld de,-?[0-9]+ add hl,de pop de)' && { echo "offset not folded into the stack address"; exit 1; } || true
	@touch $@
all: spaddrofs_asm.ok
$(call longir,deadconst,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# No load of the constant between the refill and the decrement that follows it.
deadconst_asm.asm: deadconst.c
	zcc +test -vn -mz80 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
deadconst_asm.ok: deadconst_asm.asm
	@tr -s '\t\n ' ' ' < $< | grep -qE 'ld hl,32769 (L_|xor|jp |jr |dec )' && { echo "unread constant load"; exit 1; } || true
	@touch $@
all: deadconst_asm.ok
$(call longir,framememb,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# Member accesses through the inlined pointer use the frame register.
framememb_asm.asm: framememb.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fframe-pointer -Cc--opt-disable=sp-flip -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
framememb_asm.ok: framememb_asm.asm
	@tr -s '\t\n ' ' ' < $< | grep -qE 'dec \(ix-[0-9]+\)' || { echo "member not decremented in place"; exit 1; }
	@tr -s '\t\n ' ' ' < $< | grep -qE 'inc \(ix-[0-9]+\)' || { echo "member not incremented in place"; exit 1; }
	@tr -s '\t\n ' ' ' < $< | grep -qE 'ld \(ix-[0-9]+\),1 ld \(ix-[0-9]+\),128' || { echo "constant word not stored through ix"; exit 1; }
	@tr -s '\t\n ' ' ' < $< | sed -n 's/.*\._kernel\(.*\)SECTION.*/\1/p' | grep -qE 'add hl,sp (ld \(hl\),|dec \(hl\)|inc \(hl\))' && { echo "member reached through a formed address"; exit 1; } || true
	@touch $@
all: framememb_asm.ok
$(call longir,tosdehome,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# The default build lowers the IX-frame form first, then the sp form. The sp form's loop compare must
# read the bound from HL (hl-pin), not from pop hl; push hl.
hlpinflip_asm.asm: hlpinflip.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
hlpinflip_asm.ok: hlpinflip_asm.asm
	@tr -s '\t\n ' ' ' < $< | grep -qE 'bb_[0-9]+: ld a,c sub l ld a,b sbc a,h' || { echo "no HL-resident bound compare"; exit 1; }
	@tr -s '\t\n ' ' ' < $< | grep -qE 'pop hl push hl ld a,c sub l' && { echo "bound reloaded with pop hl; push hl"; exit 1; } || true
	@touch $@
all: hlpinflip_asm.ok
# long and long long multiplies in one program; on the r800 they share its hardware routine
$(call longir,mulmix,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r800 r2ka kc160,-lm)
mulmix_asm.ok: mulmix_r800.bin
	@grep -E '^l0_mulu_32_32x32 ' mulmix_r800.map | grep -q r800 || { echo "long long multiply not in hardware on r800"; exit 1; }
	@touch $@
all: mulmix_asm.ok
# a call through a fastcall pointer: arguments in BC, on both the ret and the index register route
$(call longir,fnptrbc,std fp 8080 8085 gbz80 vm1 r4k r6k ez80 z80n z180 r800 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,fnptrbc_idx,std fp r4k ez80,-lm -Cc--opt-disable=fnptr-ret,fnptrbc.c)
$(call longir,fnptrsave_idx,std fp r800 ez80,-lm -Cc--opt-disable=fnptr-ret,fnptrsave.c)
# a call through a fastcall pointer may use IX or IY, which the function must save
$(call longir,fnptrsave,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,fnptrsave_noflip,fp,-Cc--opt-disable=sp-flip,fnptrsave.c)
# keep-a: a byte in A is not reloaded after a pointer step
$(call longir,keepa,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka kc160 kc160_fp r2ka_fp,-lm)
keepa_asm.asm: keepa.c
	zcc +test -vn -compiler=80cc -Cc-fframe-pointer -Cc--opt-disable=sp-flip -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
keepa_asm.ok: keepa_asm.asm
	@sed -n '/^\._unpack$$/,/^\._twice$$/p' $< | tr -s '\t\n ' ' ' | grep -qE 'dec hl ld a,\(ix[-+0-9]*\) ld \(hl\),a' && { echo "byte reloaded after a pointer step"; exit 1; } || true
	@touch $@
all: keepa_asm.ok
# poststep-tos, long-add-swap
$(call longir,tosstep,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,longaddswap,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka kc160 kc160_fp r2ka_fp,-lm)
tosstep_asm.asm longaddswap_asm.asm: %_asm.asm: %.c
	zcc +test -vn -clib=8080 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
tosstep_asm.ok: tosstep_asm.asm
	@tr -s '\t\n ' ' ' < $< | grep -q 'pop hl inc hl push hl dec hl' || { echo "top word not stepped in place"; exit 1; }
	@touch $@
longaddswap_asm.ok: longaddswap_asm.asm
	@sed -n '/^\._after$$/,/ret/p' $< | grep -qE 'push[[:space:]]+de' && { echo "long add pushes its operand"; exit 1; } || true
	@touch $@
all: tosstep_asm.ok longaddswap_asm.ok
# shr-inline-808x: no constant 16-bit right shift calls a helper on the 8080.
$(call longir,shrinline,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka kc160 kc160_fp r2ka_fp,-lm)
shrinline_asm.asm: shrinline.c
	zcc +test -vn -clib=8080 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
shrinline_asm.ok: shrinline_asm.asm
	@grep -qE 'call[[:space:]]+l_asr' $< && { echo "constant shift calls a helper"; exit 1; } || true
	@touch $@
all: shrinline_asm.ok
# Constant counts are inline and variable ones use the callee entry, also where there is no ldir.
$(call longir,blockalias,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp ez80 z80n z180 z180_fp kc160 kc160_fp gbz80 8080 8085,-lm)
# With __STDC_ABI_ONLY the string builtins call the plain routines: it must link.
stdcabi.ok: stdcabi.c
	zcc +test -vn -compiler=80cc $< -o stdcabi_z80.bin
	zcc +test -vn -compiler=80cc -clib=8080 $< -o stdcabi_8080.bin
	@touch $@
all: stdcabi.ok
$(call longir,memblock,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka kc160 kc160_fp r2ka_fp,-lm)
memblock_asm.asm: memblock.c
	zcc +test -vn -clib=8080 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
memblock_asm.ok: memblock_asm.asm
	@sed -n '/^\._copy16$$/,/ret/p' $< | grep -q 'block_loop' || { echo "memcpy of 16 not inline"; exit 1; }
	@sed -n '/^\._fill16$$/,/ret/p' $< | grep -q 'block_loop' || { echo "memset of 16 not inline"; exit 1; }
	@sed -n '/^\._copyn$$/,/ret/p' $< | grep -q 'memcpy_callee' || { echo "variable memcpy not a callee call"; exit 1; }
	@touch $@
all: memblock_asm.ok
# hl-park-dead: `reuse` widens a byte into DE with HL pushed around it; an asm block keeps its pair.
$(call longir,hlpark,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka kc160 kc160_fp r2ka_fp,-lm)
hlpark_asm.asm: hlpark.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
hlpark_asm.ok: hlpark_asm.asm
	@tr -s '\t\n ' ' ' < $< | grep -qE 'push hl ld a,\(bc\) ld e,a ld d,0 pop hl' && { echo "HL parked over a load that keeps it"; exit 1; } || true
	@tr -s '\t\n ' ' ' < $< | grep -qE 'push hl ld a,\(_g_b\) cpl ld d,b ld e,c pop hl' || { echo "inline asm changed"; exit 1; }
	@touch $@
all: hlpark_asm.ok
# dead-idx-home: hash_key's only index home is never read, so neither the copy nor the save may remain.
$(call longir,deadidxhome,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r800 r2ka kc160 kc160_fp r2ka_fp,-lm)
deadidxhome_asm.asm: deadidxhome.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
deadidxhome_asm.ok: deadidxhome_asm.asm
	@sed -n '/^\._hash_key/,/^\._hash_all/p' $< | grep -q 'add' || { echo "hash_key not found"; exit 1; }
	@sed -n '/^\._hash_key/,/^\._hash_all/p' $< | grep -E '^[^;]*(pop|push|ld)[[:space:]]+i[xy]' && { echo "dead index home kept"; exit 1; } || true
	@touch $@
all: deadidxhome_asm.ok
$(call longir,idx2paramlate,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# The same test built with --opt-code-speed, which lets the count take the index register.
$(call longir,idx2paramlate_speed,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm --opt-code-speed,idx2paramlate.c)
# A parameter first read after the loops no longer holds IY from entry, so the count compared inside
# the loop takes the register (`sub ixl`). That costs bytes, so it is off by default and under
# --opt-code-size, and --opt-disable=idx2-param-late turns it off even with --opt-code-speed.
idx2paramlate_def.asm: idx2paramlate.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
idx2paramlate_spd.asm: idx2paramlate.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer --opt-code-speed -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
idx2paramlate_siz.asm: idx2paramlate.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer --opt-code-speed --opt-code-size -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
idx2paramlate_dis.asm: idx2paramlate.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer --opt-code-speed -Cc--opt-disable=idx2-param-late -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
idx2paramlate_asm.ok: idx2paramlate_def.asm idx2paramlate_spd.asm idx2paramlate_siz.asm idx2paramlate_dis.asm
	@tr -s '\t\n ' ' ' < idx2paramlate_spd.asm | grep -qE 'ld a,c sub ixl ld a,b sbc a,ixh' || { echo "count not compared from a register with --opt-code-speed"; exit 1; }
	@tr -s '\t\n ' ' ' < idx2paramlate_def.asm | grep -qE 'sub ixl' && { echo "taken by default"; exit 1; } || true
	@tr -s '\t\n ' ' ' < idx2paramlate_siz.asm | grep -qE 'sub ixl' && { echo "taken under --opt-code-size"; exit 1; } || true
	@tr -s '\t\n ' ' ' < idx2paramlate_dis.asm | grep -qE 'sub ixl' && { echo "disable switch ignored"; exit 1; } || true
	@touch $@
all: idx2paramlate_asm.ok
$(call longir,stridestore,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# The constant store's address rides HL (no register home for it), so the stride keeps BC: the loop
# steps with `add iy,bc` and does not reload the stride with `pop de; push de`.
stridestore_asm.asm: stridestore.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
stridestore_off.asm: stridestore.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer -Cc--opt-disable=st-imm-hl-carry -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
stridestore_asm.ok: stridestore_asm.asm stridestore_off.asm
	@tr -s '\t\n ' ' ' < stridestore_asm.asm | grep -qE 'add iy,bc' || { echo "stride not in BC"; exit 1; }
	@tr -s '\t\n ' ' ' < stridestore_asm.asm | grep -qE 'pop de push de' && { echo "stride reloaded from the stack"; exit 1; } || true
	@tr -s '\t\n ' ' ' < stridestore_off.asm | grep -qE 'pop de push de' || { echo "disable switch ignored"; exit 1; }
	@touch $@
all: stridestore_asm.ok
$(call longir,udivconst,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# The same test built with --opt-code-speed, which expands x / 10 and x % 10 inline on the Z80 family.
$(call longir,udivconst_speed,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm --opt-code-speed,udivconst.c)
# x / K and x % K for K = 3, 7, 10 on a 16-bit value call the generic divide helper by default.
# --opt-code-speed calls the l_divu_by_K / l_divs_by_K library routines instead; --opt-code-size and
# --opt-disable=udiv-const keep the generic helper even then, and the --math16 alias does not ask.
udivconst_asm.asm: udivconst.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
udivconst_speed.asm: udivconst.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer --opt-code-speed -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
udivconst_size.asm: udivconst.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer --opt-code-speed --opt-code-size -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
udivconst_off.asm: udivconst.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer --opt-code-speed -Cc--opt-disable=udiv-const -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
udivconst_math16.asm: udivconst.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer --math16 -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
UDIV_FNS = /^\._(ud|um|sd|sm)(3|7|10)$$/
udivconst_asm.ok: udivconst_asm.asm udivconst_speed.asm udivconst_size.asm udivconst_off.asm udivconst_math16.asm
	@for v in asm speed size off math16; do awk '$(UDIV_FNS) {p=1; next} /^\._/ {p=0} p' udivconst_$$v.asm > udivconst_fns_$$v.txt; done
	@test -s udivconst_fns_speed.txt || { echo "no ud/um/sd/sm functions found"; exit 1; }
	@for k in 3 7 10; do grep -qE "call[[:space:]]+l_divu_by_$$k\$$" udivconst_fns_speed.txt || { echo "no l_divu_by_$$k call with --opt-code-speed"; exit 1; }; grep -qE "call[[:space:]]+l_divs_by_$$k\$$" udivconst_fns_speed.txt || { echo "no l_divs_by_$$k call with --opt-code-speed"; exit 1; }; done
	@grep -qE 'call[[:space:]]+(l_divu_16_16x8|l_div_u|l_div)$$' udivconst_fns_speed.txt && { echo "a generic divide helper is still called with --opt-code-speed"; exit 1; } || true
	@for v in asm size off math16; do grep -qE 'call[[:space:]]+l_div[us]_by_' udivconst_fns_$$v.txt && { echo "the $$v build calls a constant-divide routine"; exit 1; } || true; grep -qE 'call[[:space:]]+l_div' udivconst_fns_$$v.txt || { echo "no divide helper call in the $$v build"; exit 1; }; done
	@touch $@
all: udivconst_asm.ok
$(call longir,divbytecompound,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# `x /= K` takes the byte-divisor helper the plain `x / K` uses (not on kc160, 808x or gbz80, whose
# helpers differ): no call to the generic l_div_u from the compound functions.
divbytecompound_asm.asm: divbytecompound.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
divbytecompound_off.asm: divbytecompound.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer -Cc--opt-disable=div-byte-const -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
divbytecompound_asm.ok: divbytecompound_asm.asm divbytecompound_off.asm
	@awk '/^\._[dm](3|7|100|255)$$/ {p=1; next} /^\._/ {p=0} p' divbytecompound_asm.asm > divbytecompound_fns.txt
	@awk '/^\._[dm](3|7|100|255)$$/ {p=1; next} /^\._/ {p=0} p' divbytecompound_off.asm > divbytecompound_fns_off.txt
	@grep -qE 'call[[:space:]]+l_divu_16_16x8' divbytecompound_fns.txt || { echo "no byte-divisor helper call"; exit 1; }
	@grep -qE 'call[[:space:]]+l_div_u' divbytecompound_fns.txt && { echo "generic l_div_u called"; exit 1; } || true
	@grep -qE 'call[[:space:]]+l_div_u' divbytecompound_fns_off.txt || { echo "disable switch ignored"; exit 1; }
	@touch $@
all: divbytecompound_asm.ok
$(call longir,tailforward,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# A call that hands on the function's own trailing parameters is a jump (no call, no pushes, no pops);
# a swapped, changed or constant argument or a converted result stays a call, and
# --opt-disable=tail-forward brings every call back.
tailforward_asm.asm: tailforward.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
tailforward_fp.asm: tailforward.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fframe-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
tailforward_off.asm: tailforward.c
	zcc +test -vn -mz80 -compiler=80cc -Cc-fomit-frame-pointer -Cc--opt-disable=tail-forward -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
tailforward_asm.ok: tailforward_asm.asm tailforward_fp.asm tailforward_off.asm
	@for v in asm fp off; do awk '/^\._tf_[a-z0-9_]+$$/ {p=1; next} /^\._/ {p=0} p' tailforward_$$v.asm > tailforward_tf_$$v.txt; awk '/^\._tn_[a-z0-9_]+$$/ {p=1; next} /^\._/ {p=0} p' tailforward_$$v.asm > tailforward_tn_$$v.txt; done
	@test -s tailforward_tf_asm.txt && test -s tailforward_tn_asm.txt || { echo "no tf_ or tn_ functions found"; exit 1; }
	@for v in asm fp; do grep -qE '^[[:space:]]+call[[:space:]]' tailforward_tf_$$v.txt && { echo "the $$v build still calls from a forwarding function"; exit 1; } || true; grep -qE '^[[:space:]]+jp[[:space:]]+_ts_add3' tailforward_tf_$$v.txt || { echo "no jp to the callee in the $$v build"; exit 1; }; done
	@for v in asm fp off; do grep -qE '^[[:space:]]+call[[:space:]]+_ts_' tailforward_tn_$$v.txt || { echo "the $$v build does not call from a non-forwarding function"; exit 1; }; done
	@grep -qE '^[[:space:]]+call[[:space:]]+_ts_add3' tailforward_tf_off.txt 2>/dev/null || grep -qE '^[[:space:]]+call[[:space:]]+_ts_add3' tailforward_tf_off.txt || { echo "--opt-disable=tail-forward did not bring the calls back"; exit 1; }
	@touch $@
all: tailforward_asm.ok
# Every single-vreg alternative allocation of `kernel` must still compute the right answer.
# IR_X_VETO=file.c:N keeps vreg N of `kernel` out of any register home, so the allocator re-plans around
# it. With the loop pointer pushed out of BC the call target took BC, and the stacked byte argument
# overwrote HL while the tracker still believed HL held the target: `call l_jphl` jumped to the byte.
# -counter turns a hang into a failure.
fnptrbyte_veto.ok: $(SOURCES) fnptrbyte.c
	@for cfg in "-Cc-fomit-frame-pointer|" "-Cc-fframe-pointer|" "-clib=8080|-m8080" "-clib=gbz80|-mgbz80"; do \
	  zargs=$${cfg%%|*}; margs=$${cfg#*|}; \
	  for v in $$(seq 0 15); do \
	    rm -f $@.bin; \
	    IR_X_VETO=fnptrbyte.c:$$v zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -O2 $$zargs -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@.bin -m >/dev/null 2>&1 \
	      || { echo "$(RED) fnptrbyte veto $$v ($$zargs): build failed $(RESET)"; exit 1; }; \
	    $(MACHINE) $$margs -counter 80000000 $@.bin 2>&1 | grep -q "passed, 0 failed" \
	      || { echo "$(RED)" `date +%H:%M:%S` " fnptrbyte veto $$v ($$zargs): wrong result or hang $(RESET)"; exit 1; }; \
	  done; \
	done; \
	rm -f $@.bin; touch $@
all: fnptrbyte_veto.ok
# A byte store to an __sfr port needs only A. Run the binary under a Lua OUT hook and compare the bytes that
# reached the port with the expected list: 8-bit port on z80, 8080, 8085, z180, eZ80 and gbz80, 16-bit (`__banked`)
# port on the CPUs with out (c),a; each with and without --opt-code-size.
portstore_io.ok: $(SOURCES) portstore.c portstore16.c portstore_io.lua portstore.want portstore16.want
	@for cfg in "-Cc-fomit-frame-pointer|-mz80|8" "-Cc-fframe-pointer|-mz80|8" "-clib=8080|-m8080|8" "-clib=8085|-m8085|8" "-clib=z180|-mz180|8" "-clib=ez80_z80|-mez80_z80|8" "-clib=gbz80|-mgbz80|8" \
	           "-Cc-fomit-frame-pointer|-mz80|16" "-Cc-fframe-pointer|-mz80|16" "-clib=z180|-mz180|16" "-clib=ez80_z80|-mez80_z80|16"; do \
	  zargs=$${cfg%%|*}; rest=$${cfg#*|}; margs=$${rest%%|*}; bits=$${rest#*|}; \
	  src=portstore.c; want=portstore.want; [ $$bits = 16 ] && { src=portstore16.c; want=portstore16.want; }; \
	  for opt in "-O2" "-O2 --opt-code-size"; do \
	    rm -f $@.bin $@.log; \
	    zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) $$opt $$zargs -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $(SOURCES) $$src -o $@.bin -m >/dev/null 2>&1 \
	      || { echo "$(RED) $$src ($$zargs $$opt): build failed $(RESET)"; exit 1; }; \
	    PORTSTORE_IO_LOG=$@.log $(MACHINE) $$margs -lua portstore_io.lua -counter 80000000 $@.bin >/dev/null 2>&1; \
	    cmp -s $@.log $$want \
	      || { echo "$(RED)" `date +%H:%M:%S` " $$src ($$zargs $$opt): wrong bytes at the port $(RESET)"; exit 1; }; \
	  done; \
	done; \
	rm -f $@.bin $@.log; touch $@
all: portstore_io.ok
# The loop of `kernel` is ld a,(bc); out; inc bc, and its compare reads the bound from HL (hl-pin).
portstore_asm.asm: portstore.c
	zcc +test -vn -compiler=80cc -O2 -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
portstore_asm.ok: portstore_asm.asm
	@tr -s '\t\n ' ' ' < $< | grep -qE 'ld a,\(bc\) out \(_SERIAL\),a inc bc [A-Za-z0-9_]+: ld a,c sub l ld a,b sbc a,h' || { echo "port loop not in the short form"; exit 1; }
	@tr -s '\t\n ' ' ' < $< | grep -qE 'ld l,a ld h,0 out \(_SERIAL\),a' && { echo "dead widening before out"; exit 1; } || true
	@touch $@
all: portstore_asm.ok
# The same loop on gbz80 (ldh), whose store the effects model did not know either.
portstore_gbz80_asm.asm: portstore.c
	zcc +test -vn -compiler=80cc -clib=gbz80 -O2 -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
portstore_gbz80_asm.ok: portstore_gbz80_asm.asm
	@tr -s '\t\n ' ' ' < $< | grep -qE 'ld a,\(bc\) ldh \(_SERIAL\),a inc bc [A-Za-z0-9_]+: ld a,c sub l ld a,b sbc a,h' || { echo "gbz80 port loop not in the short form"; exit 1; }
	@touch $@
all: portstore_gbz80_asm.ok
tosbound_off.bin: $(SOURCES) tosbound.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=tos-bound-cmp -Cc--opt-disable=hl-pin -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: tosbound_off.bin
$(call longir,divbyte,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# Constant byte divisors call l_divu_16_16x8 on the Z80 family.
divbyte_asm.asm: divbyte.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
divbyte_asm.ok: divbyte_asm.asm
	@grep -q 'call.l_divu_16_16x8' $< || { echo "no byte-divisor helper call"; exit 1; }
	@touch $@
all: divbyte_asm.ok
divbyte_off.bin: $(SOURCES) divbyte.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=div-byte-const -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: divbyte_off.bin
$(call longir,longshiftc,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
longshiftc_off.bin: $(SOURCES) longshiftc.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=long-shift-inline -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: longshiftc_off.bin
$(call longir,inlfield,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# A large single-call static taking the address of a global is inlined when it only uses the
# pointer at fixed offsets; the call must be gone.
inlfield_asm.asm: inlfield.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
inlfield_asm.ok: inlfield_asm.asm
	@if grep -qE 'call[[:space:]]+_churn$$' $<; then echo "churn was not inlined"; exit 1; fi
	@touch $@
all: inlfield_asm.ok
inlfield_off.bin: $(SOURCES) inlfield.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=inline-single-addr -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: inlfield_off.bin
$(call longir,idxcount,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# The loop counter lives in an index half and steps with `dec iyl` / `dec iyh` (z80 family).
idxcount_asm.asm: idxcount.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
idxcount_asm.ok: idxcount_asm.asm
	@grep -qE '(dec|inc)[[:space:]]+i[xy][lh]' $< || { echo "no index-half step"; exit 1; }
	@touch $@
all: idxcount_asm.ok
idxcount_off.bin: $(SOURCES) idxcount.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=cd-counter-idxhalf -Cc--opt-disable=idxhalf-step -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: idxcount_off.bin
$(call longir,shiftprod,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# `(x*64 >> 8)` of an unsigned int is a 16-bit shift: no 32-bit shift loop in q_down.
shiftprod_asm.asm: shiftprod.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
shiftprod_asm.ok: shiftprod_asm.asm
	@awk '/^._q_down$$/{p=1;next} /^\._/{p=0} p&&!/^;/&&/shr_loop|shl_loop|call/{bad=1} END{exit bad}' $< || { echo "q_down still shifts a long"; exit 1; }
	@touch $@
all: shiftprod_asm.ok
shiftprod_off.bin: $(SOURCES) shiftprod.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=shift-product-fold -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: shiftprod_off.bin
$(call longir,condinc,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# In arms: no load hoisted out of an && into a stack slot, and no 0/1 built to add.
condinc_asm.asm: condinc.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
condinc_asm.ok: condinc_asm.asm
	@awk '/^._arms$$/{p=1;next} /^\._/{p=0} p&&/ld[[:space:]]+\(hl\),a/{n++} END{exit !(n==0)}' $< || { echo "arms: a load was hoisted out of an && chain"; exit 1; }
	@awk '/^._arms$$/{p=1;next} /^\._/{p=0} p&&/ld[[:space:]]+hl,[01]$$/{n++} END{exit !(n==0)}' $< || { echo "arms: the 0/1 is still built and added"; exit 1; }
	@touch $@
all: condinc_asm.ok
condinc_off.bin: $(SOURCES) condinc.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=cse-synth-rhs -Cc--opt-disable=cond-inc -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: condinc_off.bin
$(call longir,bccmpk,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# In scan: the BC counter is compared in place, never copied to HL first.
bccmpk_asm.asm: bccmpk.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
bccmpk_asm.ok: bccmpk_asm.asm
	@awk '/^._scan$$/{p=1;next} /^\._/{p=0} p&&/or[[:space:]]+b$$/{n++} END{exit !(n>=3)}' $< || { echo "scan: BC not compared in place"; exit 1; }
	@awk '/^._scan$$/{p=1;next} /^\._/{p=0} p&&/ld[[:space:]]+hl,bc$$/{n++} END{exit !(n==0)}' $< || { echo "scan: BC copied to HL to compare"; exit 1; }
	@touch $@
all: bccmpk_asm.ok
bccmpk_off.bin: $(SOURCES) bccmpk.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=bc-home-cmpk -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: bccmpk_off.bin
$(call longir,autofc,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# step() and place() take their argument in HL (auto-fastcall).
autofc_asm.asm: autofc.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
autofc_asm.ok: autofc_asm.asm
	@grep -q '^; Function step flags .*__z88dk_fastcall' $< || { echo "step is not fastcall"; exit 1; }
	@grep -q '^; Function place flags .*__z88dk_fastcall' $< || { echo "place is not fastcall"; exit 1; }
	@touch $@
all: autofc_asm.ok
autofc_off.bin: $(SOURCES) autofc.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=auto-fastcall -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: autofc_off.bin
autofc_off_fp.bin: $(SOURCES) autofc.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fframe-pointer -Cc--opt-disable=auto-fastcall -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: autofc_off_fp.bin
$(call longir,fastcall1,std fp 8080 8085 gbz80 r4k ez80 ez80_fp z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# ww is __z88dk_fastcall(1), and test_combos passes it both arguments in registers.
fastcall1_asm.asm: fastcall1.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
fastcall1_asm.ok: fastcall1_asm.asm
	@grep -q '^; Function ww flags .*__z88dk_fastcall(1)' $< || { echo "ww is not __z88dk_fastcall(1)"; exit 1; }
	@awk '/^._test_combos$$/{p=1;next} /^\._/{p=0} p&&after&&/^[[:space:]]+pop[[:space:]]+bc$$/{n++} {after=0} p&&/call[[:space:]]+_ww/{c++; after=1} END{exit !(c>=2 && n==0)}' $< || { echo "test_combos pushes arguments for ww"; exit 1; }
	@touch $@
all: fastcall1_asm.ok
$(call longir,popteardown,std 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
# i6's 6-byte frame is reclaimed with three `pop af`, not the add-hl-sp restore.
popteardown_asm.asm: popteardown.c
	zcc +test -vn -compiler=80cc -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
popteardown_asm.ok: popteardown_asm.asm
	@awk '/^\._i6$$/{p=1;next} /^\._/{p=0} p&&/pop[[:space:]]+af$$/{n++} p&&/ld[[:space:]]+sp,hl$$/{s++} p&&/ret$$/{exit} END{exit !(n==3)}' $< || { echo "i6 is not torn down with three pops"; exit 1; }
	@touch $@
all: popteardown_asm.ok
$(call longir,fc1swap,std 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
# On the 8085: safe() gets its first argument by `ex de,hl`, not a pop, and
# kadane()'s loop head forms its slot address with LDSI (`ld de,sp+N`).
fc1swap_asm.asm: fc1swap.c
	zcc +test -vn -clib=8085 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
fc1swap_asm.ok: fc1swap_asm.asm fc1swap80_asm.asm
	@awk '/^\._place$$/{p=1;next} /^\._/{p=0} p&&/call[[:space:]]+_safe$$/{exit !(prev !~ /pop[[:space:]]+de$$/)} p{prev=$$0}' fc1swap_asm.asm || { echo "safe's first argument is popped into DE"; exit 1; }
	@awk '/^\._kadane$$/{p=1;next} /^\._/{p=0} p&&nxt{ok=($$0 ~ /ld[[:space:]]+de,sp\+/); exit} p&&/^L_f[0-9]+_bb_1:$$/{nxt=1} END{exit !ok}' fc1swap_asm.asm || { echo "kadane's loop head does not use ld de,sp+N"; exit 1; }
	@awk '/call[[:space:]]+_look$$/{exit !(prev !~ /pop[[:space:]]+de$$/)} {prev=$$0}' fc1swap80_asm.asm || { echo "look's first argument is popped into DE"; exit 1; }
	@touch $@
fc1swap80_asm.asm: fc1swap.c
	zcc +test -vn -clib=8080 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
all: fc1swap_asm.ok
$(call longir,fc1backout,std 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
# Two-argument auto-fastcall (the default): safe() is backed out to the stack form,
# shr() keeps its registers, rgcd() (recursive) is never considered.
fc1backout_auto.bin: $(SOURCES) fc1backout.c
	$(compile)
	$(runtest)
fc1backout_auto_8085.bin: $(SOURCES) fc1backout.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) $(FPFLAG) -clib=8085 -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -m8085 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
fc1backout_asm.asm: fc1backout.c
	zcc +test -vn -clib=8085 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
fc1backout_asm.ok: fc1backout_asm.asm
	@awk '/^\._/{last=$$0} /backed out/{out=out" "last} END{exit !(out==" ._safe")}' $< || { echo "back-out did not take exactly safe()"; exit 1; }
	@touch $@
all: fc1backout_auto.bin fc1backout_auto_8085.bin fc1backout_asm.ok
$(call longir,expairhl,std 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
# On the r4k the shifted byte is built in HL straight over the dead pointer:
# no `ex de,hl` in front of `ld h,a`.
expairhl_asm.asm: expairhl.c
	zcc +test -vn -clib=rabbit4k -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
expairhl_asm.ok: expairhl_asm.asm
	@awk '/^\._crc16_ccitt$$/{p=1;next} /^\._/{p=0} p&&ex&&/ld[[:space:]]+h,a$$/{bad=1} {ex=p&&/ex[[:space:]]+de,hl$$/} END{exit bad}' $< || { echo "an ex de,hl still parks the dead pointer"; exit 1; }
	@touch $@
all: expairhl_asm.ok
$(call longir,slot0cond,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
# z80 sp: the buffer pointer, read every trip, owns offset 0 (pop hl; push hl)
# rather than the class classify() returns, tested straight after the call.
slot0cond_asm.asm: slot0cond.c
	zcc +test -vn -compiler=80cc -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
slot0cond_asm.ok: slot0cond_asm.asm
	@awk '/^\._lex$$/{p=1;next} /^\._/{p=0} p' $< | tr -s '\t\n ' ' ' | grep -q 'pop hl push hl ld a,(hl) push bc ld l,a ld h,0 call _classify' || { echo "lex() pointer lost offset 0"; exit 1; }
	@touch $@
all: slot0cond_asm.ok
$(call longir,bclong,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,jrbackcond,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
# z80: count()'s bottom test is `jp c`, not `jr c` (taken 9,999 times in 10,000).
jrbackcond_asm.asm: jrbackcond.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
jrbackcond_asm.ok: jrbackcond_asm.asm
	@awk '/^\._count$$/{p=1;next} /^\._/{p=0} p' $< | grep -qE '^[[:space:]]+jp[[:space:]]+c,' || { echo "count() back edge was relaxed to jr"; exit 1; }
	@awk '/^\._count$$/{p=1;next} /^\._/{p=0} p' $< | grep -qE '^[[:space:]]+jr[[:space:]]+c,' && { echo "count() back edge was relaxed to jr"; exit 1; } || true
	@touch $@
all: jrbackcond_asm.ok
# [bc-ranged-long] count()'s counter lives beside long arithmetic but its range
# holds no long op: it steps in BC (inc bc) on z80 and 8080.
jrbackcond_bc.ok: jrbackcond_asm.asm
	@awk '/^\._count$$/{p=1;next} /^\._/{p=0} p' $< | grep -qE '^[[:space:]]+inc[[:space:]]+bc' || { echo "count() counter is not in BC (z80)"; exit 1; }
	zcc +test -vn -clib=8080 -compiler=80cc -I$(FRAMEWORK_DIR) -S jrbackcond.c -o jrbackcond_8080_asm.asm && tr -d '\r' < jrbackcond_8080_asm.asm > jrbackcond_8080_asm.lf && mv -f jrbackcond_8080_asm.lf jrbackcond_8080_asm.asm
	@awk '/^\._count$$/{p=1;next} /^\._/{p=0} p' jrbackcond_8080_asm.asm | grep -qE '^[[:space:]]+inc[[:space:]]+bc' || { echo "count() counter is not in BC (8080)"; exit 1; }
	@touch $@
all: jrbackcond_bc.ok
$(call longir,rearbmargin,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
# z80: josephus_no_mod keeps survivor in IY (add iy,de), not in a stack slot.
rearbmargin_asm.asm: rearbmargin.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
rearbmargin_asm.ok: rearbmargin_asm.asm
	@awk '/^\._josephus_no_mod$$/{p=1;next} /^\._/{p=0} p' $< | grep -qE '^[[:space:]]+add[[:space:]]+iy,de' || { echo "josephus_no_mod: survivor is not in IY"; exit 1; }
	@touch $@
all: rearbmargin_asm.ok
rearbmargin_off.bin: $(SOURCES) rearbmargin.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=rearb-margin -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: rearbmargin_off.bin
$(call longir,pairloop,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
$(call longir,ptrwstore,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
# z80: gcd_local keeps a, b and the swap temp in registers: a byte-wise compare and
# subtract, and no stack traffic in the loop.
pairloop_asm.asm: pairloop.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
pairloop_asm.ok: pairloop_asm.asm
	@awk '/^\._gcd_local$$/{p=1;next} /^\._/{p=0} p' $< > $@.body; \
	grep -qE '^[[:space:]]+sbc[[:space:]]+a,b' $@.body || { echo "gcd_local: no byte-wise subtract"; exit 1; }; \
	! grep -qE '^[[:space:]]+(push|pop)[[:space:]]+(de|hl)|sbc[[:space:]]+hl' $@.body || { echo "gcd_local: stack or HL traffic in the loop"; exit 1; }; \
	awk '/^\._sum_to$$/{p=1;next} /^\._/{p=0} p' $< | grep -qE '^[[:space:]]+add[[:space:]]+iy,' || { echo "sum_to: accumulator left IY"; exit 1; }; \
	rm -f $@.body; touch $@
all: pairloop_asm.ok
$(call longir,rtpushpop,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
# z80: sieve_count keeps i_sq in IY (add iy,de), not in a stack slot.
rtpushpop_asm.asm: rtpushpop.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
rtpushpop_asm.ok: rtpushpop_asm.asm
	@awk '/^\._sieve_count$$/{p=1;next} /^\._/{p=0} p' $< | grep -qE '^[[:space:]]+add[[:space:]]+iy,de' || { echo "sieve_count: i_sq is not in IY"; exit 1; }
	@touch $@
all: rtpushpop_asm.ok
rtpushpop_off.bin: $(SOURCES) rtpushpop.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=rt-pushpop -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: rtpushpop_off.bin
$(call longir,bborder,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
# z80: classify() keeps its argument in HL down to the digit test, no stack read.
bborder_asm.asm: bborder.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
bborder_asm.ok: bborder_asm.asm
	@awk '/^\._classify$$/{p=1;next} /^\._/{p=0} p' $< | grep -qE '^[[:space:]]+add[[:space:]]+hl,sp' && { echo "classify still reads its argument from the stack"; exit 1; } || true
	@touch $@
all: bborder_asm.ok
bborder_off.bin: $(SOURCES) bborder.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=bb-order -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: bborder_off.bin
$(call longir,ptrlong,std fp 8080 gbz80 r4k ez80,-lm)
$(call longir,truncpush,std fp 8080 gbz80 r4k ez80 kc160 kc160_fp,-lm)
# A 16-bit index needs no 32x32 multiply: pick() has none.
all: truncpush_asm.ok
truncpush_asm.asm: truncpush.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
truncpush_asm.ok: truncpush_asm.asm
	@test $$(awk '/^\._pick$$/{p=1;next} /^\._/{p=0} p' $< | grep -cE '[[:space:]]call[[:space:]]+l_long_mult') -eq 0 || { echo "pick() still does a 32-bit multiply for its index"; exit 1; }
	@touch $@
truncpush_off.bin: $(SOURCES) truncpush.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=trunc-push -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: truncpush_off.bin
$(call longir,maskmul,std fp 8080 gbz80 r4k ez80,-lm)
# CoreMark's bit_extract product is a 16x16->16 multiply: bitx() has no 32-bit multiply call.
all: maskmul_asm.ok
maskmul_asm.asm: maskmul.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
maskmul_asm.ok: maskmul_asm.asm
	@test $$(awk '/^\._bitx$$/{p=1;next} /^\._/{p=0} p' $< | grep -cE '[[:space:]]call[[:space:]]+l_(long_mult|mulu_32_16x16)') -eq 0 || { echo "bitx() still does a 32-bit multiply"; exit 1; }
	@touch $@
maskmul_off.bin: $(SOURCES) maskmul.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=mask-mul -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: maskmul_off.bin
$(call longir,demandnarrow,std fp 8080 gbz80 r4k ez80,-lm)
# narrowed() multiplies 16 x 16: no 32-bit multiply is left in it.
all: demandnarrow_asm.ok
demandnarrow_asm.asm: demandnarrow.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
demandnarrow_asm.ok: demandnarrow_asm.asm
	@test $$(awk '/^\._narrowed$$/{p=1;next} /^\._/{p=0} p' $< | grep -cE '[[:space:]]call[[:space:]]+l_long_mult') -eq 0 || { echo "narrowed() still does a 32-bit multiply"; exit 1; }
	@touch $@
demandnarrow_off.bin: $(SOURCES) demandnarrow.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=demand-narrow -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: demandnarrow_off.bin
$(call longir,smulwide,std fp 8080 gbz80 r4k ez80,-lm)
# wide() calls the signed widening helper on z80, not the 32x32 chain.
all: smulwide_asm.ok
smulwide_asm.asm: smulwide.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
smulwide_asm.ok: smulwide_asm.asm
	@test $$(awk '/^\._wide$$/{p=1;next} /^\._/{p=0} p' $< | grep -cE '[[:space:]]call[[:space:]]+l_80cc_muls_32_16x16') -eq 1 || { echo "wide() does not call l_80cc_muls_32_16x16"; exit 1; }
	@touch $@
smulwide_off.bin: $(SOURCES) smulwide.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=signed-widen-mul -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: smulwide_off.bin
$(call longir,multu,std fp 8080 gbz80 r4k ez80,-lm)
# smul() calls l_mult_u, not the signed l_mult wrapper.
all: multu_asm.ok
multu_asm.asm: multu.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
multu_asm.ok: multu_asm.asm
	@test $$(awk '/^\._smul$$/{p=1;next} /^\._/{p=0} p' $< | grep -cE '[[:space:]]call[[:space:]]+l_mult_u$$') -eq 1 || { echo "smul() does not call l_mult_u"; exit 1; }
	@touch $@
multu_off.bin: $(SOURCES) multu.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=mult-unsigned -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: multu_off.bin
$(call longir,ivsrmul,std fp 8080 gbz80 r4k ez80,-lm)
# sum_u32() steps k * N as a running sum on a software-multiply CPU: no l_mult_u call in it.
all: ivsrmul_asm.ok
ivsrmul_asm.asm: ivsrmul.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
ivsrmul_asm.ok: ivsrmul_asm.asm
	@test $$(awk '/^\._sum_u32$$/{p=1;next} /^\._/{p=0} p' $< | grep -cE '[[:space:]]call[[:space:]]+l_mult') -eq 0 || { echo "sum_u32() still multiplies k * N"; exit 1; }
	@touch $@
ivsrmul_off.bin: $(SOURCES) ivsrmul.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=ivsr-mul -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: ivsrmul_off.bin
$(call longir,switchspeed,std fp 8080 gbz80 r4k ez80,-lm)
$(call longir,switchspeed_keep,std,-Cc--opt-disable=switch-table-speed -lm,switchspeed.c)
# the seven-case state switch is an indexed table, not a call to l_case, unless the speed bias is
# off or --opt-code-size asks for the smaller form
switchspeed_z80.asm: switchspeed.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@
switchspeed_off_z80.asm: switchspeed.c
	zcc +test -vn -compiler=80cc -Cc--opt-disable=switch-table-speed -I$(FRAMEWORK_DIR) -S $< -o $@
switchspeed_size_z80.asm: switchspeed.c
	zcc +test -vn -compiler=80cc -Cc--opt-code-size -I$(FRAMEWORK_DIR) -S $< -o $@
switchspeed_z80.ok: switchspeed_z80.asm
	@test $$(grep -c -E '^L_f[0-9]+_jt_[0-9]+:' $<) -eq 1 || { echo "$< has no table dispatch"; exit 1; }
	@test $$(grep -c -E 'call[[:space:]]+l_case' $<) -eq 0 || { echo "$< calls l_case"; exit 1; }
	@touch $@
switchspeed_off_z80.ok switchspeed_size_z80.ok: %.ok: %.asm
	@test $$(grep -c -E 'call[[:space:]]+l_case' $<) -eq 1 || { echo "$< does not call l_case"; exit 1; }
	@touch $@
all: switchspeed_z80.ok switchspeed_off_z80.ok switchspeed_size_z80.ok
$(call longir,licmstore,std fp 8080 gbz80 r4k ez80,-lm)
licmstore_off.bin: $(SOURCES) licmstore.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=licm-store-addr -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: licmstore_off.bin
$(call longir,ivsrzx,std fp 8080 gbz80 r4k ez80,-lm)
ivsrzx_off.bin: $(SOURCES) ivsrzx.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=ivsr-zx -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: ivsrzx_off.bin
$(call longir,bytehomeloop,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
$(call longir,idxaccum,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r800 r2ka kc160,-lm)
$(call longir,deldstep,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
$(call longir,dehomedef,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,divconst,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
divconst_off.bin: $(SOURCES) divconst.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=div-range,div-pow2-assign -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: divconst_off.bin
$(call longir,callkeep,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,blockscope,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,ptrrow,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,addrinit,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,sizeofbits,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,fixedaddr,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,wordwalk,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,cforms,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,statcast,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,firstmember,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)

# volvalue: repeated reads and writes through a pointer to a volatile.
$(call longir,volvalue,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160)
$(call longir,stepargs,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,f16store,std fp,--math32 -lmath16)
$(call longir,fnptrregs,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,parambyte,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,bytediv,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,bytepark,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
$(call longir,bytepark_call,std fp 8080 8085 gbz80 vm1 r4k ez80 z80n z180 r800 r2ka r6k kc160,-lm)
bytepark_call_off.bin: $(SOURCES) bytepark_call.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fomit-frame-pointer -Cc--opt-disable=byte-park-call -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
# f_store8 parks the call result; f_setjmp keeps its byte in the frame.
bytepark_call_asm.ok: bytepark_call.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o bytepark_call_asm.asm && tr -d '\r' < bytepark_call_asm.asm > bytepark_call_asm.lf && mv -f bytepark_call_asm.lf bytepark_call_asm.asm
	@B=`awk '/^\._f_store8$$/ {p=1; next} p && /^\._/ {exit} p' bytepark_call_asm.asm | grep -v C_LINE | tr '\n\t' '; '`; \
	case "$$B" in *"push hl; call _ping; pop hl;"*) ;; *) echo "bytepark_call: f_store8 does not park: $$B"; exit 1;; esac
	@B=`awk '/^\._f_setjmp$$/ {p=1; next} p && /^\._/ {exit} p' bytepark_call_asm.asm | grep -v C_LINE | tr '\n\t' '; '`; \
	case "$$B" in *"push af;"*"call l_setjmp;"*) echo "bytepark_call: byte parked across setjmp: $$B"; exit 1;; esac
	@rm -f bytepark_call_asm.asm
	@touch $@
all: bytepark_call_off.bin bytepark_call_asm.ok
bytepark_off.bin: $(SOURCES) bytepark.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fomit-frame-pointer -Cc--opt-disable=byte-park -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
# test_flag parks its loaded byte and needs no frame.
bytepark_asm.ok: bytepark.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o bytepark_asm.asm && tr -d '\r' < bytepark_asm.asm > bytepark_asm.lf && mv -f bytepark_asm.lf bytepark_asm.asm
	@B=`awk '/^\._test_flag$$/ {p=1; next} p && /^\._/ {exit} p' bytepark_asm.asm | tr '\n\t' '; '`; \
	case "$$B" in *"push af;"*"pop hl; and h;"*) ;; *) echo "bytepark: test_flag does not park its byte: $$B"; exit 1;; esac; \
	case "$$B" in *"dec sp"*) echo "bytepark: test_flag still has a frame: $$B"; exit 1;; esac
	@rm -f bytepark_asm.asm
	@touch $@
all: bytepark_off.bin bytepark_asm.ok
$(call longir,acclate,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
$(call longir,acclate_gm,std fp,--genmath,acclate.c)
$(call longir,signdiv,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
$(call longir,i64x,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
$(call longir,muldivwidth,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
$(call longir,mul32width,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
$(call longir,puresef,std fp 8080 gbz80 r4k ez80,-lm)
# z80: mul0e keeps the live terms only (xtime called 1 + 2 + 3 times), not the dead 4-call chain.
all: puresef_asm.ok
puresef_asm.asm: puresef.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
puresef_asm.ok: puresef_asm.asm
	@test $$(awk '/^\._mul0e$$/{p=1;next} /^\._/{p=0} p' $< | grep -cE '[[:space:]]call[[:space:]]+_xt$$') -le 6 || { echo "mul0e still calls xt for a term multiplied by zero"; exit 1; }
	@touch $@
puresef_off.bin: $(SOURCES) puresef.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=pure-sef -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: puresef_off.bin
$(call longir,hcallconst,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
$(call longir,nopdrop,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160,-lm)
$(call longir,shrdehl,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# `(unsigned)(p >> 8)` of a product in DEHL moves two bytes down and leaves D, E alone.
shrdehl_asm.asm: shrdehl.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
shrdehl_asm.ok: shrdehl_asm.asm
	@awk '/^._mid8$$/{p=1;next} /^\._/{p=0} p&&/ld[[:space:]]+(e,d|d,0)/{n++} END{exit !(n==0)}' $< || { echo "mid8 still sets the dead high word"; exit 1; }
	@touch $@
all: shrdehl_asm.ok
shrdehl_off.bin: $(SOURCES) shrdehl.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=shr-narrow-dehl -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: shrdehl_off.bin
$(call longir,mulwide,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# The constant multiplies are shifts, not calls of the multiply helper, and the two
# constant calls of qscale are inlined.
mulwide_asm.asm: mulwide.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
mulwide_asm.ok: mulwide_asm.asm
	@awk '/^._fast_one$$/{p=1;next} /^\._/{p=0} p&&/call[[:space:]]+l_mulu_32_16x16/{n++} END{exit !(n==0)}' $< || { echo "fast_one still calls l_mulu_32_16x16"; exit 1; }
	@awk '/^._scaled$$/{p=1;next} /^\._/{p=0} p&&/call[[:space:]]+_qscale/{n++} END{exit !(n==1)}' $< || { echo "scaled: the constant calls of qscale are not inlined"; exit 1; }
	@touch $@
all: mulwide_asm.ok
# The same on the 8080, where the product goes through l_long_mult_u.
mulwide_asm8080.asm: mulwide.c
	zcc +test -vn -clib=8080 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@
mulwide_asm8080.ok: mulwide_asm8080.asm
	@awk '/^._fast_one$$/{p=1;next} /^\._/{p=0} p&&/call[[:space:]]+l_long_mult/{n++} END{exit !(n==0)}' $< || { echo "fast_one still calls l_long_mult on the 8080"; exit 1; }
	@awk '/^._scaled$$/{p=1;next} /^\._/{p=0} p&&/call[[:space:]]+_qscale/{n++} END{exit !(n==1)}' $< || { echo "scaled: the constant calls of qscale are not inlined on the 8080"; exit 1; }
	@touch $@
all: mulwide_asm8080.ok
mulwide_off.bin: $(SOURCES) mulwide.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=mul-const-shift -Cc--opt-disable=inline-const-mul -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: mulwide_off.bin
$(call longir,countdown,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
countdown_off.bin: $(SOURCES) countdown.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=countdown -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: countdown_off.bin
$(call longir,nestedhome,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,ecounter,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
ecounter_asm.asm: ecounter.c
	zcc +test -vn -compiler=80cc -Cc-fframe-pointer -Cc--opt-disable=bc-hl-djnz -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
ecounter_asm.ok: ecounter_asm.asm
	@awk '/^\._crc16_e/{p=1;next} p&&/^; Function/{exit} p' $< | grep -qE '^[[:space:]]dec[[:space:]]+e$$' || { echo "no dec e in crc16_e"; exit 1; }
	@touch $@
all: ecounter_asm.ok
ecounter_off.bin: $(SOURCES) ecounter.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=cd-counter-ehome -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: ecounter_off.bin
$(call longir,postppstore,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,hibyte,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,bcshift,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,i64narrowglobal,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,hintwidth,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,longmaskpush,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,purestore,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,purefn,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
all: purefn_calls.ok
purefn_calls.asm: purefn.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@
purefn_calls.ok: purefn_calls.asm
	@test $$(grep -cE 'call[[:space:]]+_pd_' $<) -eq 0
	@for f in ip_st ip_vol ip_call ip_forever ip_ptr; do test $$(grep -cE "call[[:space:]]+_$$f\$$" $<) -ge 1 || { echo "missing call to $$f"; exit 1; }; done
	@touch $@
$(call longir,licmcall,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# hoist_*: the call is made outside the loop (the number is how many loops still
# surround it); keep_*: it stays in its loop.
licmcall_asm.asm: licmcall.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
licmcall_asm.ok: licmcall_asm.asm licmcall_loop.awk
	@for t in hoist_xor:hc_sum:0 hoist_add:hc_k:0 hoist_cond:hc_len:0 hoist_chain:hc_k:0 hoist_chain:hc_inc:0 \
	  zero_trip:hc_sum:0 top_n:hc_sum:0 top_expr:hc_sum:0 hoist_inner:hc_sum:1 \
	  top_break:hc_sum:1 top_cond:hc_sum:1 top_store:hc_sum:1 \
	  hoist_local:hc_vm:0 keep_esc:hc_esc:1 keep_mix:hc_mix:1 \
	  keep_store:hc_sum:1 keep_var:hc_sq:1 keep_cond:hc_k:1 keep_effect:hc_k:1; do \
	  f=$${t%%:*}; r=$${t#*:}; c=$${r%%:*}; want=$${r##*:}; \
	  got=$$(awk -v fn=$$f -v callee=$$c -f licmcall_loop.awk $<); \
	  test "$$got" = "$$want" || { echo "$$f: $$c is in $$got loops, want $$want"; exit 1; }; done
	@touch $@
all: licmcall_asm.ok
licmcall_off.bin: $(SOURCES) licmcall.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=licm-call -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: licmcall_off.bin
$(call longir,aliaspick,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,i64step,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,ullreassoc,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp)
# castfold.c: (int)(double) of an integer folds only inside 24 bits.
$(call longir,castfold,std fp 8080 8085,-lm)
# membernull.c: a compound literal and a second member have no symbol.
$(call longir,membernull,std fp 8080 8085)
# sideexit.c: a block left from its middle. assignop.c: the value of `x op= y`.
$(call longir,sideexit,std fp z80n 8080 8085 gbz80 vm1 r2ka ez80 kc160 z180 r4k r6k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
$(call longir,assignop,std fp z80n 8080 8085 gbz80 vm1 r2ka ez80 kc160 z180 r4k r6k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)
# Every unit step is a helper step: no 64-bit add or subtract is left.
i64step_asm.asm: i64step.c
	zcc +test -vn -mz80 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
i64step_asm.ok: i64step_asm.asm
	@sed -n '/^\._add1/,/^\._popcount:/p;/^\._popcount/,/^\._test_i64step/p' $< | grep -qE 'call	l_i64_sub$$' && { echo "unit step left as a subtract"; exit 1; } || true
	@grep -q 'l_i64_dec' $< && grep -q 'l_i64_inc' $< || { echo "no helper step"; exit 1; }
	@sed -n '/^\._sub1$$/,/C_LINE/p' $< | grep -q 'l_i64_dec' || { echo "x - 1 not a decrement"; exit 1; }
	@touch $@
all: i64step_asm.ok
$(call longir,i64clrlsb,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# Each matched form calls the helper; the unmatched ones keep the AND.
i64clrlsb_asm.asm: i64clrlsb.c
	zcc +test -vn -mz80 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
i64clrlsb_asm.ok: i64clrlsb_asm.asm
	@sed -n '/^\._right$$/,/^\._test_i64clrlsb$$/p' $< | grep -c 'call	l_i64_clrlsb$$' | grep -qx 9 || { echo "wrong number of clrlsb calls"; exit 1; }
	@for f in right left addm1 deref glob ispow2 popcount sclr; do sed -n "/^\._$$f$$/,/C_LINE/p" $< | grep -q 'l_i64_and' && { echo "$$f not matched"; exit 1; }; done; true
	@touch $@
all: i64clrlsb_asm.ok
$(call longir,widestore,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# The same with a 4-byte MBF double, whose in-place global read took another store path.
widestore_mbf.bin: $(SOURCES) widestore.c
	$(call compile,-Cc-fomit-frame-pointer --math-mbf32)
	$(runtest)
all: widestore_mbf.bin
$(call longir,attrpos,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# The attributes act: the calls stay, the naked body has one ret, and both warnings are given.
attrpos_asm.asm: attrpos.c
	zcc +test -vn -mz80 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ 2> attrpos_asm.log $(ASM_LF)
attrpos_asm.ok: attrpos_asm.asm
	@for f in after_static after_type with_params; do grep -qE "(call|jp)	_$$f$$" $< || { echo "noinline lost on $$f"; exit 1; }; done
	@test `sed -n '/^\._bare$$/,/C_LINE/p' $< | grep -cE '^	ret$$'` -eq 1 || { echo "naked lost"; exit 1; }
	@grep -qE '^; Function by_callee flags .* __z88dk_callee' $< && grep -qE '^; Function by_callee_static flags .* __z88dk_callee' $< || { echo "z88dk_callee lost"; exit 1; }
	@grep -qE '^; Function by_fastcall flags .* __z88dk_fastcall' $< || { echo "z88dk_fastcall lost"; exit 1; }
	@grep -q "'old_one' is deprecated" attrpos_asm.log && grep -q "'must_use', declared nodiscard" attrpos_asm.log || { echo "warning lost"; exit 1; }
	@touch $@
all: attrpos_asm.ok
$(call longir,longclrlsb,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# Each matched form calls the helper; the unmatched ones keep the AND.
longclrlsb_asm.asm: longclrlsb.c
	zcc +test -vn -mz80 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
longclrlsb_asm.ok: longclrlsb_asm.asm
	@sed -n '/^\._right$$/,/^\._test_longclrlsb$$/p' $< | grep -c 'call	l_long_clrlsb$$' | grep -qx 9 || { echo "wrong number of clrlsb calls"; exit 1; }
	@for f in right left addm1 deref glob ispow2 popcount sclr; do sed -n "/^\._$$f$$/,/C_LINE/p" $< | grep -qE 'call	l_long_and|and	\\(|and	a,\\(ix' && { echo "$$f not matched"; exit 1; }; done; true
	@touch $@
all: longclrlsb_asm.ok
$(call longir,pureattr,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# hoist_*: the call is made outside the loop; keep_*: it stays; drop_unused: it is not made.
pureattr_asm.asm: pureattr.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
pureattr_asm.ok: pureattr_asm.asm licmcall_loop.awk
	@for t in hoist_pure:pa_sum:0 hoist_const:pa_const:0 hoist_repro:pa_repro:0 hoist_unseq:pa_unseq:0 \
	  hoist_redecl:pa_redecl:0 hoist_def_only:pa_proto_plain:0 keep_plain:pa_plain:1 keep_store:pa_sum:1 \
	  drop_unused:pa_sum:none; do \
	  f=$${t%%:*}; r=$${t#*:}; c=$${r%%:*}; want=$${r##*:}; \
	  got=$$(awk -v fn=$$f -v callee=$$c -f licmcall_loop.awk $<); \
	  test "$$got" = "$$want" || { echo "$$f: $$c is in $$got loops, want $$want"; exit 1; }; done
	@touch $@
all: pureattr_asm.ok
pureattr_off.bin: $(SOURCES) pureattr.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=pure-attr -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: pureattr_off.bin
$(call longir,purelibc,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
# hoist_*: the library call is made outside the loop; keep_*: it stays.
purelibc_asm.asm: purelibc.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
purelibc_asm.ok: purelibc_asm.asm licmcall_loop.awk
	@for t in hoist_len:strlen_fastcall:0 hoist_sum:strlen_fastcall:0 hoist_sum:abs_fastcall:0 hoist_chr:strlen_fastcall:0 \
	  hoist_more:atoi_fastcall:0 hoist_more:strnlen_callee:0 hoist_more:strcasecmp_callee:0 \
	  keep_store:strlen_fastcall:1 keep_ptr:strlen_fastcall:1; do \
	  f=$${t%%:*}; r=$${t#*:}; c=$${r%%:*}; want=$${r##*:}; \
	  got=$$(awk -v fn=$$f -v callee=$$c -f licmcall_loop.awk $<); \
	  test "$$got" = "$$want" || { echo "$$f: $$c is in $$got loops, want $$want"; exit 1; }; done
	@touch $@
all: purelibc_asm.ok
purelibc_off.bin: $(SOURCES) purelibc.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=pure-attr -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: purelibc_off.bin
$(call longir,ldhioff,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
$(call longir,sizelong,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,--opt-code-size -lm,sizelong.c)
all: sizelong_calls.ok
sizelong_calls.asm: sizelong.c
	zcc +test -vn -compiler=80cc --opt-code-size -I$(FRAMEWORK_DIR) -S $< -o $@
sizelong_calls.ok: sizelong_calls.asm
	@test $$(grep -c 'call[[:space:]]*l_80cc_load32' $<) -ge 4
	@test $$(grep -c 'call[[:space:]]*l_80cc_store32' $<) -ge 4
	@touch $@
$(call longir,fixed,std fp)
$(call longir,sdcccall,std fp kc160 kc160_fp,,sdcccall.c $(JPTH))
$(call longir,wr,std fp,,word_resident.c)
$(call longir,fp_promote,std fp)
$(call longir,fp_promote_reg,std,-fp-mode=ieee --math16 --math32)
$(call longir,fp_promote_f48f16,std,--math48 --math16)
$(call longir,fp_promote_accum,std,--genmath)
$(call longir,aggregate_init,std fp)
$(call longir,fnptr_fastcall,std fp,,fnptr_fastcall.c $(JPTH))
all:	fnptr_fastcall_noidx.bin
$(call longir,fnptr_fastcall,gbz80 8080 8085,-lm)
$(call longir,faslot,std fp)
$(call longir,libcall_abi,std fp)
$(call longir,const_mult,std ez80 ez80_fp fp)
$(call longir,cmp_gt,std fp)
$(call longir,cmp_sign,std fp)
$(call longir,remat,std r6k r2ka r4k fp r6k_fp r2ka_fp r4k_fp)
$(call longir,idxcmp,std fp)
$(call longir,ixdcmp,std fp)
$(call longir,dehome,std fp)
$(call longir,looppr,std fp)
$(call longir,redwb,std fp,-DREDWB_CHK=34070u)
all:	redwb_8080.bin
$(call longir,addrcse,std fp,-DADDRCSE_CHK=32076u)
$(call longir,idxhome,std fp)
$(call longir,longlong,std 8080 8085 vm1 gbz80 fp)
$(call longir,bitfield,std fp)
$(call longir,umaxd,std fp)
$(call longir,ternwiden,std fp)
$(call longir,fp_to_int,std fp)
$(call longir,fp_to_int_reg,std,-fp-mode=ieee --math16 --math32)
$(call longir,linewrap,std fp)
$(call longir,widen,std fp)
$(call longir,hwmul,std z180 ez80 z80n kc160 fp z180_fp ez80_fp z80n_fp kc160_fp r800 r800_fp)
$(call longir,narrowmul,std fp 8080 r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,derefcmp,std fp)
$(call longir,bytecmp,std fp 8080 gbz80 r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,bremat,std fp 8080 gbz80 r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,fclong,std fp 8080 gbz80 r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,memberarr,std fp 8080 gbz80 r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,statscope,std fp 8080 gbz80 r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,byteparam,std fp 8080 gbz80 r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,fcparam,std fp 8080 gbz80 r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,storecall,std fp 8080 gbz80 r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,compoundwiden,std fp 8080 gbz80 r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,ivsr_lftr,std fp ez80 ez80_fp kc160 kc160_fp r4k r4k_fp)
$(call longir,binop_bc,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,binop_bc,8080 gbz80,-lm)
$(call longir,callsplit,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,callsplit,8080 8085 gbz80,-lm)
$(call longir,jrelax,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,jrelax,8080 gbz80,-lm)
$(call longir,slotaddr,std fp vm1)
$(call longir,slotaddr,gbz80 8085 8080 ez80_fp,-lm)
$(call longir,shrmask,std fp)
$(call longir,shrmask,gbz80 8085 8080,-lm)
$(call longir,idxbase,std fp)
$(call longir,idxbase,gbz80 8080,-lm)
$(call longir,idxderef,std fp ez80 ez80_fp z180 kc160 kc160_fp r800 r800_fp r2ka r4k r2ka_fp r4k_fp)
$(call longir,idxderef,gbz80 8080,-lm)
$(call longir,idxderef,z180_fp,-DNO_FAR_FLOAT)
$(call longir,tailmerge,std fp)
$(call longir,tailmerge,8080 gbz80,-lm)
$(call longir,byteshr,std fp)
$(call longir,byteshr,8080 8085 gbz80 ez80,-lm)
$(call longir,blayout,std fp)
$(call longir,blayout,8080 gbz80 ez80 ez80_fp,-lm)
$(call longir,retthread,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,retthread,8080 gbz80,-lm)
$(call longir,dsword,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,dsword,8080 gbz80,-lm)
$(call longir,prepush,std fp)
$(call longir,prepush,8080 gbz80,-lm)
$(call longir,constern,std fp)
$(call longir,constern,8080,-lm)
$(call longir,naked,std fp)
$(call longir,naked,8080,-lm)
$(call longir,longmask,std fp)
$(call longir,longmask,8080,--math-mbf32)
$(call longir,voidhoist,std fp)
$(call longir,szstatic,std fp)
$(call longir,deaddef,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,deaddef,8080,-lm)
$(call longir,dsub,std fp)
$(call longir,dsub,8085 8080,-lm)
$(call longir,longshl,std fp)
$(call longir,longshl,8085 8080 vm1 gbz80,-lm)
$(call longir,lhlx,std fp)
$(call longir,lhlx,8085 8080,-lm)
$(call longir,derefw,std fp)
$(call longir,derefw,8085 8080 z180_fp,-lm)
$(call longir,depark,std fp)
$(call longir,depark,8085 8080,-lm)
$(call longir,ldsiaddr,std fp 8085 8080,-lm)
all:	ldsiaddr_8085_keep.bin
$(call longir,ldhiaddr,std fp 8085 8080,-lm)
all:	ldhiaddr_8085_keep.bin
$(call longir,znadda,std fp z80n z80n_fp 8080,-lm)
$(call longir,incmem,std fp 8080 gbz80 8085 r4k,-lm)
$(call longir,leafa,std fp ez80 ez80_fp 8080,-lm)
$(call longir,cfescape,std fp 8080 gbz80 8085 r4k,-lm)
all:	cfescape_ez80.bin
$(call longir,aliaswr,std fp 8080 gbz80 8085 r4k,-lm)
all:	aliaswr_ez80.bin
$(call longir,csealias,std fp 8080 gbz80 8085 r4k,-lm)
all:	csealias_ez80.bin
$(call longir,longmultgate,std fp 8080 gbz80 8085 r4k ez80,-lm)
$(call longir,ivpair,std fp r4k ez80 z80n,-lm)
$(call longir,idxstep,std fp r4k ez80 z80n,-lm)
$(call longir,cmpkload,std fp 8080 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,addkreg,std fp 8080 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,bcsavegrp,std fp 8080 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,downloop,std fp 8080 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,ptrescape,std fp 8080 gbz80 8085 r4k,-lm)
all:	ptrescape_ez80.bin
$(call longir,ptrfuzz,std fp 8080 gbz80 8085 r4k,-lm)
all:	ptrfuzz_ez80.bin
$(call longir,fuzz_1037,std fp,-lm)
$(call longir,fuzz_1039,std fp,-lm)
$(call longir,fuzz_161,std fp,-lm)
$(call longir,fuzz_214,std fp,-lm)
$(call longir,fuzz_232,std fp,-lm)
$(call longir,fuzz_2496,std fp,-lm)
$(call longir,fuzz_2734,std fp,-lm)
all:	fuzzp_1232.bin fuzzp_1232_fp.bin
all:	fuzzp_1428.bin fuzzp_1428_fp.bin
all:	fuzzp_1478b.bin fuzzp_1478b_fp.bin
all:	fuzzp_325.bin fuzzp_325_fp.bin
all:	fuzzp_4735.bin fuzzp_4735_fp.bin
all:	fuzzp_6486.bin fuzzp_6486_fp.bin
all:	fuzzp_7421.bin fuzzp_7421_fp.bin
all:	fuzzp_k2_8085.bin
all:	fuzzp_480_kc160.bin fuzzp_480_kc160_fp.bin
all:	fuzzp_929_r6k.bin fuzzp_929_r6k_fp.bin
all:	fuzzp_5075_r2ka.bin fuzzp_5075_r2ka_fp.bin
all:	fuzzp_5629_z80n.bin fuzzp_5629_z80n_fp.bin
all:	fuzzp_327_kc160.bin fuzzp_327_kc160_fp.bin
all:	fuzzp_351_r2ka.bin fuzzp_351_r2ka_fp.bin
all:	fuzzp_326_r2ka.bin fuzzp_326_r2ka_fp.bin
all:	fuzzp_7255.bin fuzzp_7255_fp.bin
all:	fuzzp_6302.bin fuzzp_6302_fp.bin
$(call longir,leaimm,std fp)
$(call longir,leaimm,8085 8080,-lm)
$(call longir,csparam,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,csparam,8080 gbz80,-lm)
$(call longir,rotl32,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,rotl32,8080 8085 vm1 gbz80 ez80 z80n z180 r800 kc160 kc160_fp,-lm)
rotl32_asm.asm: rotl32.c
	zcc +test -vn -clib=8080 -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
rotl32_asm.ok: rotl32_asm.asm
	@grep -qE 'call[[:space:]]+l_ls[lr]_dehl' $< && { echo "constant rotate calls a helper"; exit 1; } || true
	@touch $@
all: rotl32_asm.ok
$(call longir,mux,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,mux,8080 gbz80,-lm)
$(call longir,demorgan,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,demorgan,8080,-lm)
$(call longir,pack16,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,pack16,8080 gbz80,-lm)
$(call longir,homeexit,std fp)
$(call longir,homeexit,8080 gbz80,-lm)
$(call longir,cmphi,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,cmphi,8080 gbz80,-lm)
$(call longir,sfr,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,sfr,8080,-lm)
$(call longir,boolbyte,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,boolbyte,8080 gbz80,-lm)
$(call longir,narrowld,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,narrowld,8080 gbz80,-lm)
$(call longir,dsshare,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,dsshare,8080 gbz80,-lm)
$(call longir,addridx,std fp r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,addridx,8080 8085,-lm)
$(call longir,unionmem,std fp)
$(call longir,bfcse,std fp)
$(call longir,castcse,std fp)
$(call longir,shrnarrow,std fp)
$(call longir,shrnarrow,8080 gbz80,-lm)
$(call longir,copta,std fp)
$(call longir,copta,8080 gbz80,-lm)
$(call longir,ivacc,std fp)
$(call longir,ivacc,8080 gbz80,-lm)
$(call longir,cmpsign,std fp)
$(call longir,cmpsign,8080 gbz80,-lm)
$(call longir,parremat,std fp)
$(call longir,parremat,8080 gbz80,-lm)
$(call longir,widen2,std fp)
$(call longir,fnptr_fastcall,r6k r2ka r4k r6k_fp r2ka_fp r4k_fp)
$(call longir,rabmul,std fp r2ka r4k r6k 8080 r2ka_fp r4k_fp r6k_fp)
$(call longir,delive,std fp 8085 z80n 8080,-lm)
$(call longir,dewiden,std fp 8080 gbz80 r4k,-lm)
$(call longir,regcopyflow,std fp)
$(call longir,regcopyflow,gbz80,-lm)
$(call longir,shrdeadl,std fp)
$(call longir,shrdeadl,8080,-lm)
$(call longir,shrtbac,std fp)
$(call longir,shrtbac,gbz80 8080,-lm)
$(call longir,leapro,std fp ez80_fp 8080,-lm)
$(call longir,longmemrhs,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,longmemrhs,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,longmempark,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,longmempark,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,retmerge,std fp 8080 8085 gbz80 r4k ez80,-lm)
$(call longir,bytecleanup,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,bytecleanup,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,byterange,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,byterange,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,bcbytes,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,bcbytes,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,shrbytesrc,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,shrbytesrc,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,jrelax_size,std fp,--opt-code-size,jrelax.c)
$(call longir,jrelax_uncond,std fp,--opt-jr-uncond,jrelax.c)
$(call longir,bytepack,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,bytepack,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,varshift,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,varshift,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,packbe,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,packbe,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,packregs,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,packregs,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,bitopwiden,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,bitopwiden,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,horner,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,horner,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,boolcarry,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,boolcarry,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,bytedirect,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,bytedirect,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,sdivp2,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,sdivp2,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,licmsize,std fp,--opt-code-size)
$(call longir,cseimm,std fp 8080 8085 gbz80 r4k ez80 z80n z180,-lm)
$(call longir,cseimm,kc160 r2ka kc160_fp r2ka_fp)
$(call longir,bshiftspan,std fp,--opt-code-size)
$(call longir,longbytes,std fp)
$(call longir,longbytes,8080 gbz80,-lm)
$(call longir,clampcmp,std fp)
$(call longir,clampcmp,8080 gbz80,-lm)
$(call longir,crossprod,std fp)
$(call longir,crossprod,8080 gbz80,-lm)
$(call longir,crossprodf,std fp)
$(call longir,crossprodf,8080 gbz80,-lm)

# Non-z80 IR coverage. gbz80/8080/8085 run the long long tests. math16
# stays off on those CPUs. They link -lm.
# ticks runs them with the CPU flag and no -b (their crt0 sets the origin).
# Statements wrapped after their first token — a lexer/line-buffer
# regression, CPU-independent, so plain z80 is enough.
# IR coverage-gap regressions — own binary (long_ir.c is at the MSX 64K
# ceiling). z80 is --genmath (6-byte). gbz80/8080/8085 link -lm.
# struct/union by-value params. gbz80/8080/8085 link -lm. The
# non-z80 variants exercise the no-`ldir` struct block-copy (__z80asm__ldir).
# _Accum fixed-point codegen — z80 only (l_fix16_* helpers).
# __sdcccall(1) calling convention — z80 (z180/z80n share the ABI), and
# kc160 (no SDCC port; zsdcc builds kc160 in z80 mode, so same ABI).
sdcccall.bin: | sdcccall_fp.bin

# Hardware multiply (IR_MUL) — built for every CPU with an inline multiply
# path plus the default z80 (l_mult fallback); values are CPU-agnostic.
homeexitdead_gbz80_keep.bin: $(SOURCES) homeexitdead.c
	IR_OFF=home-exit-dead zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) $(FPFLAG) -clib=gbz80 -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mgbz80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# Check that all four ll_*dec* sites call l_i64_dec and that the
# discarded-result steps use the in-memory helpers.
widestep_calls.bin: widestep.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) $(FPFLAG) -I$(FRAMEWORK_DIR) -S $< -o widestep_calls.asm
	@test `grep -c 'call[[:space:]]*l_i64_dec' widestep_calls.asm` -ge 4 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: l_i64_dec not called $(RESET)" ; exit 1; }
	@test `grep -c 'call[[:space:]]*l_long_inc_mhl' widestep_calls.asm` -ge 3 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: l_long_inc_mhl not called $(RESET)" ; exit 1; }
	@test `grep -c 'call[[:space:]]*l_long_dec_mhl' widestep_calls.asm` -ge 3 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: l_long_dec_mhl not called $(RESET)" ; exit 1; }
	@touch $@

# IR_BC_STEP_CALL re-arbitrates dc_streq after a home demotion; the rerun's
# rejected DE pick restores a BC tenant over a B byte pack made meanwhile.
derefcmp_bcstep.bin: $(SOURCES) derefcmp.c
	IR_BC_STEP_CALL=1 $(compile)
	$(runtest)

derefcmp_bcstep_8080.bin: $(SOURCES) derefcmp.c
	IR_BC_STEP_CALL=1 zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) $(FPFLAG) -clib=8080 -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -m8080 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# Byte-wise (ix+d) int compare fold. sp build (fold fp-gated → inert) validates
# the ordinary compare path; ixdcmp_fp below exercises the fold itself.
# fp-mode: params are (ix+d) slots, so every relation folds byte-wise in place.
# General DE-home co-design. sp build: feature inert (fp-only) → validates the
# ordinary path. fp build (-Cc-fframe-pointer): the inlined binary searches home lo/hi
# in DE across the loop — exercises the compare fold, add hl,de, indexed deref,
# and ex-de-hl home-def.
# Loop register allocator Phase A: two walking pointers homed BC+DE across a
# loop (strcmp/strcpy), the `stpp` post-step-store fusion and gp (de) deref.
# Both sp and fp builds exercise it; the assert is width-independent.
# Reduction write-back DE-home (in-place `a[i]=f(sum)`; fp-only feature):
# plain / masked / OR / XOR / struct-field write-backs
# that keep the running sum in DE across the store. fp build exercises the
# feature; sp build validates the inert (ordinary) path. Host-verified checksum.
redwb_8080.bin: $(SOURCES) redwb.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8080 -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -DREDWB_CHK=34070u -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -m8080 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# smax0: the signed-bound clamp. 8080 has no `bit`, so it takes the
# `ld a,h; add a,a` form; _keep is the three-op opt-out.
# add hl,bc / sbc hl,bc with a BC-resident operand — z80 sp+fp plus 8080/gbz80
# (which emulate sbc hl,de, so exercise the byte-wise C/B subtract path).
# Call-bounded live-range splitting (IR_CALLSPLIT): a spilled reused word value
# BC-resident in a call-free >=3-read span, slotted across the calls it crosses.
# z80 sp+fp plus 8080/gbz80 (byte-wise `ld bc,hl` + slot store).
# Index-half BYTE HOME (second byte home in IYL/IXL). sp-mode (the default
# compile) has IY free, so this build exercises the index-half home on z80;
# the assert is width-independent so gbz80/8080/8085 validate the slot fallback.
# fp-mode: exercises INTERVAL REUSE of the index reg — mix2's `len` param owns IY
# only at entry (end = data+len), then `b` reuses IYL for the loop. The sp build
# above has IY free outright; this one proves the live-interval overlap path.
# Direct byte-to-DE widening. Keep this on the index-half-capable CPUs as
# well as plain Z80 so the shared lowering is exercised in each enabled path.
directwiden_ez80_z80.bin: $(SOURCES) directwiden.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=ez80_z80 -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mez80_z80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# Same test in FRAME-POINTER mode: the index-half signed compare
# (ld a,iyl; sub (ix+d); ...) is fp-only + index-half-CPU-only, so the sp build
# above exercises only the push iy;pop hl fallback. This binary hits the fp path.
# Same word-residency tests in FRAME-POINTER mode. The word DE-home — and its
# region-exit-flush hoist (the sum stored once at the loop exit, not per iter) —
# is fp-only, so the sp-built wr.bin above never exercises it. This binary does.
# Register-tier floats (f16 + IEEE-32) name --math16 --math32 on the recipe.
# Implicit register-float->integer conversions — same mode/libs as
# fp_promote_reg. The acc-tier sibling fp_to_int.bin is --genmath.
# f48 double + _Float16 (sp mode). l_f48_f16tof / l_f48_ftof16 are math48.
# _Accum ↔ f48 double. z80 has genmath; the cimpl fix16 helpers are in that library.
clean::
	rm -f *.bin *.map *.asm *.o ../../framework/*.o

# fc_ret dispatch path (no spare index reg: fnptr pushed, `ret`-dispatched).
# z80 with IR_NO_IDX2 forces it while keeping the i64 (__i64_acc) tests — the
# only place the fc_ret + long-long &__i64_acc early-push is exercised. The
# gbz80/8080/8085 variants (no i64) hit the same path natively and cover the
# long-arg value-return that a `pop af`/`pop de` fnptr shuttle corrupted.
fnptr_fastcall_noidx.bin: $(SOURCES) fnptr_fastcall.c $(JPTH)
	IR_NO_IDX2=1 $(compile)
	$(runtest)

# Branch relaxation (jp -> jr, IR_JR): conditional forms that have a jr, a
# forward span too long to relax (must stay jp — also a build-time canary for
# the size bound), nested loops with an in-loop unconditional jump, and copt's
# #JI inversion window. z80 sp+fp plus 8080 (no jr at all — must be untouched)
# and gbz80 (jr present, different encodings).
# vm1 deliberately WITHOUT --math-mbf32: that library has never been built for
# vm1 (see longshl_vm1), and this test does not need it. vm1 is the variant that
# catches the slot-address carry bug — the z80 build allocates differently and
# does not form the shape.
# Dead WORD spill elision (IR_DEADSTORE width-2 / IR_DSWORD): a dead call-result
# slot store is elided and the value rides HL; the read-back, call-returned-
# pointer store base, and two-live-results cases must keep their slots. z80
# sp+fp, 8080 (has xchg, so in scope) and gbz80 (excluded from the width-2 half
# — pins that the exclusion holds).
# Per-BB dead-def elimination: the `int r = 0; r += f()`
# delegating shape whose init const-fold strands, plus the mid-block-branch
# hazard (a def, a conditional exit, then a redefinition) that must NOT be
# elided -- the first version of the pass got that wrong and umaxd caught it.
ldsiaddr_8085_keep.bin: $(SOURCES) ldsiaddr.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8085 -Cc--opt-disable=ldsi-addr -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -m8085 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

ldhiaddr_8085_keep.bin: $(SOURCES) ldhiaddr.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8085 -Cc--opt-disable=ldhi-addr -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -m8085 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

lcallflags_8085_keep.bin: $(SOURCES) lcallflags.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8085 -Cc--opt-disable=l-call-flags -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -m8085 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

gbwordmem_gbz80_keep.bin: $(SOURCES) gbwordmem.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=gbz80 -Cc--opt-disable=gb-word-mem -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mgbz80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

gbsmallframe_gbz80_keep.bin: $(SOURCES) gbsmallframe.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=gbz80 -Cc--opt-disable=gb-small-frame -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mgbz80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

ivsrsup_8080_rckeep.bin: $(SOURCES) ivsrsup.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8080 -Cc--opt-disable=ivsr-recompute -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -m8080 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

dsubbc_8085_keep.bin: $(SOURCES) dsubbc.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8085 -Cc--opt-disable=dsub-bc -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -m8085 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

hlmemcarry_gbz80_keep.bin: $(SOURCES) hlmemcarry.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=gbz80 -Cc--opt-disable=hl-mem-carry,block-layout-rounds -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mgbz80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

decallasm_8085_keep.bin: $(SOURCES) decallasm.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8085 -Cc--opt-disable=de-call-asm -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -m8085 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

hcallstash_8085.bin: $(SOURCES) hcallstash.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8085 -DMATH16 -D__MATH_MATH16 -fp-mode=ieee -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m --math16 -lmath32_8085
	@$(MACHINE) -m8085 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

hcallstash_8080.bin: $(SOURCES) hcallstash.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8080 -DMATH16 -D__MATH_MATH16 -fp-mode=ieee -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m --math16 -lmath32_8080
	@$(MACHINE) -m8080 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

mathstash_8085.bin: $(SOURCES) ../math/math.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8085 -DMATH16 -D__MATH_MATH16 -DMATH_SPECIALS -fp-mode=ieee -DMATH_LIBRARY="\"\\\"Math16-8085\\\"\"" -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m --math16 -lmath32_8085
	@$(MACHINE) -m8085 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

gbstorea_gbz80_keep.bin: $(SOURCES) gbstorea.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=gbz80 -Cc--opt-disable=gb-store-a -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mgbz80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

cfescape_ez80.bin: $(SOURCES) cfescape.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=ez80_z80 -fframe-pointer -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mez80_z80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

aliaswr_ez80.bin: $(SOURCES) aliaswr.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=ez80_z80 -fframe-pointer -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mez80_z80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

csealias_ez80.bin: $(SOURCES) csealias.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=ez80_z80 -fframe-pointer -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mez80_z80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

ptrescape_ez80.bin: $(SOURCES) ptrescape.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=ez80_z80 -fframe-pointer -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mez80_z80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

ptrfuzz_ez80.bin: $(SOURCES) ptrfuzz.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=ez80_z80 -fframe-pointer -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mez80_z80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }


# Reduced programs from the differential fuzzer (see the comment in each file).
fuzzp_1232.bin: fuzzp_1232.c fuzzp_1232.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_1232.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_1232.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_1232_fp.bin: fuzzp_1232.c fuzzp_1232.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_1232.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_1232.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_1428.bin: fuzzp_1428.c fuzzp_1428.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_1428.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_1428.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_1428_fp.bin: fuzzp_1428.c fuzzp_1428.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_1428.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_1428.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_1478b.bin: fuzzp_1478b.c fuzzp_1478b.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_1478b.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_1478b.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_1478b_fp.bin: fuzzp_1478b.c fuzzp_1478b.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_1478b.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_1478b.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_325.bin: fuzzp_325.c fuzzp_325.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_325.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_325.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_325_fp.bin: fuzzp_325.c fuzzp_325.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_325.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_325.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_4735.bin: fuzzp_4735.c fuzzp_4735.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_4735.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_4735.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_4735_fp.bin: fuzzp_4735.c fuzzp_4735.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_4735.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_4735.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_6486.bin: fuzzp_6486.c fuzzp_6486.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_6486.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_6486.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_6486_fp.bin: fuzzp_6486.c fuzzp_6486.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_6486.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_6486.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_7421.bin: fuzzp_7421.c fuzzp_7421.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_7421.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_7421.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_7421_fp.bin: fuzzp_7421.c fuzzp_7421.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_7421.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_7421.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_k2_8085.bin: fuzzp_k2.c fuzzp_k2.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8085  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_k2.c -o $@ -m
	@$(MACHINE) -m8085 $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_k2.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_480_kc160.bin: fuzzp_480.c fuzzp_480.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=kc160  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_480.c -o $@ -m
	@$(MACHINE) -mkc160 $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_480.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_480_kc160_fp.bin: fuzzp_480.c fuzzp_480.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=kc160 -fframe-pointer  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_480.c -o $@ -m
	@$(MACHINE) -mkc160 $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_480.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_929_r6k.bin: fuzzp_929.c fuzzp_929.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=rabbit6k  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_929.c -o $@ -m
	@$(MACHINE) -mr6k $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_929.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_929_r6k_fp.bin: fuzzp_929.c fuzzp_929.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=rabbit6k -fframe-pointer  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_929.c -o $@ -m
	@$(MACHINE) -mr6k $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_929.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_5075_r2ka.bin: fuzzp_5075.c fuzzp_5075.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=rabbit  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_5075.c -o $@ -m
	@$(MACHINE) -mr2ka $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_5075.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_5075_r2ka_fp.bin: fuzzp_5075.c fuzzp_5075.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=rabbit -fframe-pointer  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_5075.c -o $@ -m
	@$(MACHINE) -mr2ka $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_5075.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_5629_z80n.bin: fuzzp_5629.c fuzzp_5629.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=z80n  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_5629.c -o $@ -m
	@$(MACHINE) -mz80n $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_5629.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_5629_z80n_fp.bin: fuzzp_5629.c fuzzp_5629.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=z80n -fframe-pointer  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_5629.c -o $@ -m
	@$(MACHINE) -mz80n $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_5629.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_327_kc160.bin: fuzzp_327.c fuzzp_327.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=kc160  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_327.c -o $@ -m
	@$(MACHINE) -mkc160 $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_327.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_327_kc160_fp.bin: fuzzp_327.c fuzzp_327.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=kc160 -fframe-pointer  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_327.c -o $@ -m
	@$(MACHINE) -mkc160 $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_327.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_351_r2ka.bin: fuzzp_351.c fuzzp_351.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=rabbit  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_351.c -o $@ -m
	@$(MACHINE) -mr2ka $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_351.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_351_r2ka_fp.bin: fuzzp_351.c fuzzp_351.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=rabbit -fframe-pointer  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_351.c -o $@ -m
	@$(MACHINE) -mr2ka $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_351.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_326_r2ka.bin: fuzzp_326.c fuzzp_326.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=rabbit  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_326.c -o $@ -m
	@$(MACHINE) -mr2ka $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_326.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_326_r2ka_fp.bin: fuzzp_326.c fuzzp_326.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=rabbit -fframe-pointer  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_326.c -o $@ -m
	@$(MACHINE) -mr2ka $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_326.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_7255.bin: fuzzp_7255.c fuzzp_7255.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_7255.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_7255.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_7255_fp.bin: fuzzp_7255.c fuzzp_7255.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_7255.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_7255.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_6302.bin: fuzzp_6302.c fuzzp_6302.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_6302.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_6302.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

fuzzp_6302_fp.bin: fuzzp_6302.c fuzzp_6302.want
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) fuzzp_6302.c -o $@ -m
	@$(MACHINE) -b msx $@ | tr -d '\r' | grep -v '^Ticks' | grep -v '^$$' | head -2 | diff - fuzzp_6302.want || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
	@echo "$(GREEN)" `date +%H:%M:%S` " Test completed $(RESET)"

# Ranged BC home for a reassigned PARAM: the const-multiply chain reads the
# multiplicand 7-8x in one write-free span, so the param earns BC over it. Pins
# the back-edge hazard -- the param is reassigned outside the span and the loop
# uses BC transiently as a deref base, so the belief must NOT survive the back
# edge. z80 sp+fp plus 8080/gbz80.
# 32-bit ROTATE_LEFT lowering (gen_rotl): byte permute + single-bit rotates.
# The right-hand bit step seeds the carry with bit0 of L (ld a,l / rrca)
# instead of shifting it out and branching it back, so the wrap bit is the
# thing to pin -- every amount 1..31, both directions, three vectors.
# 8080/8085 are excluded from the fusion (no CB shifts) and lower via the
# shift helpers, so they cover the other path.
# Bitwise SELECT identity (ir_match "mux"): (x&y)|(~x&z) == z^(x&(y^z)).
# Turns a TREE (two live 32-bit intermediates, parked with push/pop and merged
# through an SP-derived pointer) into a CHAIN (one, carried in the register
# cache). Pins the algebra in both selector-slot orders, the masked-blit
# spelling, width 2, and the two non-firing guards (shared ~x, volatile).
# De Morgan in the complement-REMOVING direction: (~x)&(~y) -> ~(x|y) and the
# dual. Two live complements become one chained value and a NOT disappears
# (12 instructions at width 4). Pins both directions (the apply must emit the
# DUAL operator), width 2, and the non-firing shared-temp guard.
# 16-bit byte-pack fold (packbytes width-2 arm, both endiannesses). Endianness
# is one test: offset-shift/8 constant is little-endian, offset+shift/8 is big.
# Big-endian needs a byte reversal, which at width 2 IS a rotate by 8, so it
# reuses IR_ROTL -- no new IR op. Pins both spellings at even/odd offsets, that
# width-4 big-endian still computes right via the UNFOLDED path, and volatile.
# Unsigned width-2 bound compare against a constant with a ZERO LOW BYTE:
# `i < K` is exactly `hi(i) < hi(K)`, so the lowerer compares high bytes only
# (ld a,h; cp H) instead of ld hl / ld de / and a / sbc hl,de. Pins the branch
# POLARITY (< is carry, >= is no-carry) and the equality case at K-1/K/K+1, and
# that a non-zero low byte does NOT narrow. Both modes plus 8080 and gbz80.
# Byte-width comparison results (narrow_def_kind + commit_flag_bool): a compare
# dst narrows to width 1 and the boolean is built in A, not HL. Pins the exact
# 0/1 per kind and polarity (a wrong skip condition inverts it silently) and
# that the one-byte commit does not overrun a neighbouring slot. z80 sp+fp,
# 8080 (jp-based skip, no jr) and gbz80 (sign-flipped signed compares).
# Byte-width narrowing of a LOAD (ldmem_narrowable): a load read only as a byte
# reads one byte. Every word here has a nonzero high byte, so reading the wrong
# end shows up as a wrong sum. `walk` pins the post-step exclusion -- `*p++` on
# a word pointer steps by two, and the byte lowering steps by one.
# Dead-store elision across a COALESCED slot (IR_DS_SHARE). emu.c's read_reg /
# write_reg reduced to their shape: a pointer local defined in TWO branches and
# read back through a switch. That is the one reader shape the coalesced-read
# veto must keep vetoing -- on the def that rides a register nothing writes the
# slot, so the read is served by the store the elision wanted to drop. Run with
# IR_DS_SHARE=1 to exercise the refinement.
# Symbol-address add whose INDEX is still live in DE afterwards (copt #ADDR).
# The rule folds `ex de,hl; ld hl,_sym; add hl,de` -> `ld de,_sym; add hl,de`;
# same address, but the index no longer survives in DE. 8085 is the target that
# builds that shape (LDSI+LHLX leaves the index in DE across the add and
# reclaims it with a later ex de,hl), hence %notcpu 8085 on the rule. Without
# it the 8085 build HANGS. 8080 is the control -- same clib family, unaffected.
# A cast's value is its TARGET TYPE, not just its operand — two casts of one
# subexpression to different widths are different expressions. Sibling of
# bfcse.bin: same nodes_equivalent() defect, one node type along.
# A PARAMETER's incoming value is an INVISIBLE def, so a parameter assigned once
# under a condition is NOT the single-def constant remat took it for:
# `int floor0(int v) { if (v<0) v=0; return v+1; }` loaded `ld hl,0` for the
# parameter and returned 1 for every input. See the file header.
# A string-literal address (IR_LD_STR) is a rematerialisable constant: LICM no
# longer hoists it into a loop-long frame slot and a call argument no longer
# stores it to a slot only to reload it. See the file header.
# A zero-argument near indirect call reads its target from HL, so the target's
# frame copy is not stored; every other position keeps its slot. See the file
# header.
# A call argument with control flow (?:, &&, ||) no longer forces the earlier
# arguments through frame slots: pure argument lists are reordered so the pushes
# stay in one block. Impure lists keep left-to-right. See the file header.
# An unconditional jump to the label directly below it is deleted in the final
# text (the shared return block is emitted last, so the block above it ends in
# one). Non-adjacent jumps stay. See the file header.
# A BC temp may be defined by the very op that is the last read of an existing
# BC tenant (an index dying at its own shift), so the doubled value stays in BC
# instead of a frame slot. See the file header.
# A constant operand of && / || in a condition is folded away; the live
# operand keeps its side effects. See the file header.
# Two unsigned bytes compare in A (`ld a,x; cp y`). See the file header.
# A pointer-read byte goes straight to its register where A is dead. See the file header.
# Signed relational compares of two bytes sign-extend the operands. See the file header.
# Byte add/sub read their operands in place; the subtrahend in A is negated. See the file header.
# A byte set in if/else arms or a nested ternary survives the join. See the file header.
# A field-store chain through a call-result pointer. See the file header.
# Two arms sharing a tail, one falling into the join. See the file header.
# An sp-mode function with a plain near indirect call no longer saves IX (the
# call never touches it); the fastcall dispatch still does. Z80 family only, and
# always built without the frame pointer: the test overwrites IX. See the file
# header.
# A signed compare may drop its 7-byte sign correction only when BOTH operands
# are provably non-negative. Pins the two ways the proof goes wrong: a PARAMETER
# has an invisible def (caught in the wild by depark's satband(-5)), and a value
# that only rises can wrap past 32767. See the file header.
# A value REASSIGNED many times and read once per write fell between the two BC
# gates (write-once vs hot) and landed in a slot. It may now take BC when its
# range is call-free and uncontended, which puts a MULTIPLY-DEFINED value in a
# register — so every def must stamp BC coherently. See the file header.
# A copt fold must not delete a LIVE definition of A: folding the byte-global
# widen `ld a,(_g); ld l,a; ld h,0` to `ld hl,(_g); ld h,0` kills the A the NEXT
# widen of the same byte reads. Costs no bytes to fix, so only a value check
# finds it — see the file header.
# A truncated long shift computes only the bytes that survive, trimming both
# ends and flipping direction past K%8 == 4. The must-NOT-fire half (a result
# also read at full width) is the valuable one — see the file header.

# Rabbit coverage: the suites that already earn non-z80 variants. Every
# long_ir suite passes on r2ka/r4k/r6k in both modes, so the set is a CI-cost
# choice, not a capability one. The float suites are left out because the
# global CFLAGS link unsuffixed -lmath16 (the z80 build). A Rabbit
# half-float target needs -lmath16_r2ka, so the float suites stay off these rows.


# --- Rabbit 2000 ---

# --- Rabbit 4000 ---

# Local aggregate field promotion: positive scalar replacement plus escaping
# and overlapping views that must retain their memory representation.
$(call longir,aggpromote,std fp 8080 gbz80)

# idx2 live-range reuse: a non-overlapping param/counter pair sharing the
# slot, and an overlapping pair that must NOT share it.
$(call longir,idx2reuse,std fp ez80 ez80_fp 8080 gbz80)
$(call longir,idx2reuse_keep,std fp,-Cc--opt-disable=idx2-reuse,idx2reuse.c)
all:	idx2reuse_fp_keep.bin
all:	idx2reuse_ez80_fp_keep.bin

# IVSR induction pointer in idx2 (IX/IY): ez80/kc160/rabbit only, where
# ivsr_lftr's walking pointer now also homes in the index register.
$(call longir,ivsr_lftr,8080 gbz80,-lm)
$(call longir,ivsr_lftr_keep,std,-Cc--opt-disable=smax0 -lm,ivsr_lftr.c)
$(call longir,derearb,std fp)
$(call longir,derearb,8080 gbz80,-lm)
$(call longir,derearb_keep,std,-Cc--opt-disable=de-rearb -lm,derearb.c)

# ez80 gates lifted once ticks priced ld rr,(ix+d) at 5: an sp index home
# across calls (cmp_sign, bytecmp), IVSR redundant-pointer suppression
# (ivsrsup), fp remat-lea (slotaddr). _keep restores all three exclusions.
all:	ivsrsup_ez80_keep.bin
all:	slotaddr_ez80_fp_keep.bin
$(call longir,cmp_sign,ez80,-lm)
$(call longir,bytecmp,ez80,-lm)

ivsrsup_ez80_keep.bin: $(SOURCES) ivsrsup.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=ez80_z80 -Cc--opt-disable=idx2-call-ez80,ivsr-suppress-ez80,remat-lea-ez80fp -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mez80_z80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

slotaddr_ez80_fp_keep.bin: $(SOURCES) slotaddr.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=ez80_z80 -fframe-pointer -Cc--opt-disable=idx2-call-ez80,ivsr-suppress-ez80,remat-lea-ez80fp -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mez80_z80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# ez80 `ld hl,(hl)` word reads and the tos-rmw fold (push hl ... pop de
# cancelled around a stack-top read-modify-write); _keep variants opt out.
all:	blayout_ez80_ihl_keep.bin
$(call longir,blayout_tosrmw_keep,std,-Cc--opt-disable=tos-rmw -lm,blayout.c)
all:	blayout_tosrmw_8080_keep.bin

blayout_ez80_ihl_keep.bin: $(SOURCES) blayout.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=ez80_z80 -Cc--opt-disable=ez80-hl-ihl -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mez80_z80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

blayout_tosrmw_8080_keep.bin: $(SOURCES) blayout.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8080 -Cc--opt-disable=tos-rmw -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -m8080 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# remat-lea-call: &local rematerialised as a call argument counts the words
# [slot-bitop-de / mask-shl-a] post-render folds that replaced copt #285r / #285q.
$(call longir,postfold,std fp z180_fp z80n_fp ez80_fp r4k_fp)
all:	postfold_keep.bin

postfold_keep.bin: $(SOURCES) postfold.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -Cc--opt-disable=slot-bitop-de -Cc--opt-disable=mask-shl-a -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# [#DE7 / reg-int-literal / hcall-commit / remat-imm32 / f32-prepush] register-tier floats.
# f32wide_de7: with hcall-commit off the f32->int result takes the TOS store,
# which copt #DE7 rewrites; c_twice reads DE after it.
$(call longir,f32wide,std fp kc160 kc160_fp ez80_fp,-fp-mode=ieee --math16 --math32 -DHAVE_F16)
$(call longir,f32wide_mbf,std fp,--math-mbf32,f32wide.c)
$(call longir,f32wide,8085,--math32)
$(call longir,f32wide,gbz80 8080,-lm)
all:	f32wide_r2ka.bin
$(call longir,f32wide_wmkeep,std fp,$(WMKEEP) -fp-mode=ieee --math16 --math32 -DHAVE_F16,f32wide.c)
$(call longir,f32wide_keep,std,-Cc--opt-disable=reg-int-literal -Cc--opt-disable=remat-imm32 -Cc--opt-disable=f32-prepush -fp-mode=ieee --math16 --math32 -DHAVE_F16,f32wide.c)
all:	f32wide_de7.bin

f32wide_r2ka.bin: $(SOURCES) f32wide.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=rabbit -fframe-pointer --math32 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mr2ka $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

WMKEEP = -Cc--opt-disable=wide-mem -Cc--opt-disable=wide-mem-store -Cc--opt-disable=acc-phi -Cc--opt-disable=f32-prepush-groups -Cc--opt-disable=f32-hcall-reg -Cc--opt-disable=f32-rhs-last -Cc--opt-disable=symidx-mem-late -Cc--opt-disable=st2ld-wide-keep -Cc--opt-disable=bc-call-meta -Cc--opt-disable=f32-prepush-pop -Cc--opt-disable=dead-slot-wide -Cc--opt-disable=retry-ir-restore -Cc--opt-disable=frameless-reset

f32wide_de7.bin: $(SOURCES) f32wide.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -Cc--opt-disable=hcall-commit -fp-mode=ieee --math16 --math32 -DHAVE_F16 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# [acc-drop-wide / acc-int-literal / acc-pool-operand] wide results read from the accumulator.
$(call longir,accwide,std fp ez80,--genmath)
$(call longir,accwide_keep,std,-Cc--opt-disable=acc-f2int-store -Cc--opt-disable=acc-drop-wide -Cc--opt-disable=acc-int-literal -Cc--opt-disable=acc-pool-operand --genmath,accwide.c)
$(call longir,accwide_wmkeep,std,-Cc--opt-disable=wide-mem -Cc--opt-disable=acc-phi --genmath,accwide.c)
$(call longir,accwide,z180 r2ka r2ka_fp,--math-bbc)
all:	accwide_kc160.bin

accwide_kc160.bin: $(SOURCES) accwide.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=kc160 -fframe-pointer --math-bbc -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mkc160 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# [prepush-straddle] a value defined inside a pre-pushed group and read after its call.
$(call longir,prestrad,std fp 8080 gbz80 r2ka ez80,-lm)

# [ivsr-ez80-byte] ez80 keeps walking pointers against a byte-bounded counter.
$(call longir,ivsrbyte,std ez80 ez80_fp,-lm)
all:	ivsrbyte_ez80_keep.bin

ivsrbyte_ez80_keep.bin: $(SOURCES) ivsrbyte.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=ez80_z80 -Cc--opt-disable=ivsr-ez80-byte -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mez80_z80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# already pushed; _keep restores the no-call gate.
$(call longir,remacall,std fp 8080 gbz80 r2ka ez80_fp,-lm)
$(call longir,remacall_keep,std,-Cc--opt-disable=remat-lea-call -lm,remacall.c)

# ds-fp-store (dead word stores to (ix+d) dropped, never below the frame) and
# dead-sp-addr (unused `ld hl,N; add hl,sp`); _keep opts out of both.
$(call longir,dsfp,std fp 8080 gbz80 ez80_fp z180_fp,-lm)
all:	dsfp_fp_keep.bin

dsfp_fp_keep.bin: $(SOURCES) dsfp.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -Cc--opt-disable=ds-fp-store,dead-sp-addr -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# yield-total (byteshr on ez80), deref-width (derefw), de-keep-hl (idxderef
# on ez80 fp); _keep variants opt out.
all:	byteshr_ez80_yt_keep.bin
all:	derefw_dw_keep.bin
all:	idxderef_ez80_fp_dkh_keep.bin

byteshr_ez80_yt_keep.bin: $(SOURCES) byteshr.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=ez80_z80 -Cc--opt-disable=yield-total -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mez80_z80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

derefw_dw_keep.bin: $(SOURCES) derefw.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -Cc--opt-disable=deref-width -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

idxderef_ez80_fp_dkh_keep.bin: $(SOURCES) idxderef.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=ez80_z80 -fframe-pointer -Cc--opt-disable=de-keep-hl -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mez80_z80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# A word home placed after a rejected DE pick is demoted when the restored
# tenant shares its pair (hist_pass hung on z80 fp).
$(call longir,latepair,std fp)
$(call longir,latepair,8080,-lm)

# de-rearb: a rejected word DE-home pick, lowered again without a DE-class home.
# 8085 BC word reload via LDSI+LHLX. 8080 is the no-LHLX control.
$(call longir,lhlxbc,std fp 8085 8080,-lm)
all:	lhlxbc_8085_keep.bin
$(call longir,byteret,std fp 8085,-lm)
$(call longir,byteret_keep,std,-Cc--opt-disable=byte-ret -lm,byteret.c)
all:	byteret_8085_keep.bin
all:	byteret_fp_keep.bin
$(call longir,unarybyte,std fp 8080 8085 gbz80 r2ka r4k r6k r2ka_fp r4k_fp r6k_fp)
$(call longir,unarybyte_keep,std fp,-Cc--opt-disable=narrow-byte,unarybyte.c)

lhlxbc_8085_keep.bin: $(SOURCES) lhlxbc.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8085 -Cc--opt-disable=lhlx-bc -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -m8085 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

byteret_fp_keep.bin: $(SOURCES) byteret.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -Cc--opt-disable=byte-ret -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

byteret_8085_keep.bin: $(SOURCES) byteret.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8085 -Cc--opt-disable=byte-ret -lm -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -m8085 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# Byte-only unary results narrow after C integer promotion; wide consumers
# retain the promoted value. Compile once with narrow-byte disabled so the
# suite also exercises the unchanged, wider lowering.
idx2reuse_fp_keep.bin: $(SOURCES) idx2reuse.c
	$(call compile,-Cc-fframe-pointer -Cc--opt-disable=idx2-reuse)
	$(runtest)

idx2reuse_ez80_fp_keep.bin: $(SOURCES) idx2reuse.c
	$(call compile_ez80_z80,-Cc-fframe-pointer -Cc--opt-disable=idx2-reuse)
	$(runtest_ez80_z80)

# [dead-slot-drop] untouched frame slots dropped by a verified re-render;
# slotdrop_r2ka also takes the restore-the-slots fallback.
$(call longir,slotdrop,std fp gbz80 8080 z180_fp r2ka)
all:	slotdrop_keep.bin

slotdrop_keep.bin: $(SOURCES) slotdrop.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -Cc--opt-disable=dead-slot-drop -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# [small-frame-fast] 4-byte frames: ld hl,-4 form on z180, four dec sp on ez80/kc160.
$(call longir,smallframe,std z180 kc160 kc160_fp 8080 8085 r800 fp r800_fp)
$(call longir,smallframe,z180_fp,-DNO_FAR_FLOAT)
all:	smallframe_ez80_z80.bin smallframe_ez80_z80_fp.bin
all:	smallframe_kc160_keep.bin

smallframe_ez80_z80.bin: $(SOURCES) smallframe.c
	$(compile_ez80_z80)
	$(runtest_ez80_z80)

smallframe_ez80_z80_fp.bin: $(SOURCES) smallframe.c
	$(call compile_ez80_z80,-Cc-fframe-pointer)
	$(runtest_ez80_z80)

smallframe_kc160_keep.bin: $(SOURCES) smallframe.c
	$(call compile_kc160,-Cc--opt-disable=small-frame-fast)
	$(runtest_kc160)

# [ss-evidence] lazy-spill stores dropped when no slot read was emitted.
$(call longir,ssevid,std fp 8080 gbz80 z180_fp r2ka ez80_fp kc160 r2ka_fp kc160_fp)
all:	ssevid_keep.bin
all:	ssevid_gbz80_keep.bin
$(call longir,ssevid_byte_keep,std,-Cc--opt-disable=ss-byte,ssevid.c)

ssevid_keep.bin: $(SOURCES) ssevid.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -Cc--opt-disable=ss-evidence -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

ssevid_gbz80_keep.bin: $(SOURCES) ssevid.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=gbz80 -Cc--opt-disable=ss-keep-hl -Cc--opt-disable=gb-hl-to-de -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mgbz80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# [trunc-store-bc] byte store of a truncated word counter, and the shapes that must not fuse.
$(call longir,trstore,std fp 8080 gbz80 r2ka ez80 ez80_fp z180,-lm)


# [self-ops] block-local value equivalence folds, and the shapes that must not fold.
$(call longir,selfops,std fp 8080 gbz80 r2ka ez80 z180,-lm)


# [pair-bitop] word bit ops between register words, a DE-stepped counter, and dead/live loop exits.
$(call longir,pairbitop,std fp 8080 gbz80 r2ka ez80 z180 8085,-lm)


# [ivsr-share] derived induction addresses that share a pointer, and ones that must not.
$(call longir,ivsrshare,std fp 8080 gbz80 r2ka ez80 z180 8085,-lm)


# [cmp-k-signed] signed word compare against a constant, byte-wise through A.
$(call longir,cmpks,std fp 8080 gbz80 r2ka ez80 z180 8085 vm1,-lm)


# [iv-narrow-unsigned] byte-narrowed loop counters compared unsigned, around the 127/128 and 254/255 edges.
$(call longir,ivnu,std fp 8080 gbz80 r2ka ez80 z180,-lm)

# Rabbit 2000/3000 have no `sub hl,de` (z80asm makes it a helper call).
rabsub_asm.bin: rabsub.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -mr2ka -I$(FRAMEWORK_DIR) -S $< -o rabsub_r2ka.asm
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -mr4k -I$(FRAMEWORK_DIR) -S $< -o rabsub_r4k.asm
	@test `grep -c 'sub[[:space:]]*hl,de' rabsub_r2ka.asm` -eq 0 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: sub hl,de on r2ka $(RESET)" ; exit 1; }
	@test `grep -c 'sub[[:space:]]*hl,de' rabsub_r4k.asm` -ge 1 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: no native sub hl,de on r4k $(RESET)" ; exit 1; }
	@rm -f rabsub_r2ka.asm rabsub_r4k.asm

# Relaxation size model: exact on z80/r2ka, loose on ez80/kc160/r4k in a
# function with an __asm block.
jrtight_asm.bin: jrtight.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -mz80 -I$(FRAMEWORK_DIR) -S $< -o jrtight_z80.asm
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -mr2ka -I$(FRAMEWORK_DIR) -S $< -o jrtight_r2ka.asm
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -mez80_z80 -I$(FRAMEWORK_DIR) -S $< -o jrtight_ez80.asm
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -mkc160 -I$(FRAMEWORK_DIR) -S $< -o jrtight_kc160.asm
	@for c in z80 r2ka; do test `grep -c '^[[:space:]]*jr[[:space:]]*z,' jrtight_$$c.asm` -ge 1 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: branch not relaxed on $$c $(RESET)" ; exit 1; }; done
	@for c in ez80 kc160; do test `grep -c '^[[:space:]]*jp[[:space:]]*z,' jrtight_$$c.asm` -ge 1 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: asm function relaxed on $$c $(RESET)" ; exit 1; }; done
	@rm -f jrtight_z80.asm jrtight_r2ka.asm jrtight_ez80.asm jrtight_kc160.asm

bytearg_fp_off.bin: $(SOURCES) bytearg.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -Cc--opt-disable=arg-hi-dc -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

joinacc_asm.bin: joinacc.c
	@for f in "" "-fframe-pointer" "--reserve-regs-iy"; do \
	  zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) $$f -DASMONLY -I$(FRAMEWORK_DIR) -S $< -o joinacc_a.asm || exit 1; \
	  test `grep -ci '[^a-z]iy' joinacc_a.asm` -eq 0 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: join value homed in IY ($$f) $(RESET)" ; exit 1; }; \
	done; rm -f joinacc_a.asm

$(call longir,poststep_copy,std fp z80n z180 ez80 8080 8085 gbz80 r2ka kc160 z80n_fp z180_fp ez80_fp r2ka_fp kc160_fp)
all:	fcast_const.bin
$(call longir,fcast_const,fp z80n z180 ez80 8080 8085 gbz80 r2ka kc160 z80n_fp z180_fp ez80_fp r2ka_fp kc160_fp)
fcast_const.bin: $(SOURCES) fcast_const.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -I$(FRAMEWORK_DIR) -S fcast_const.c -o fcast_const_a.asm
	@if grep -Eq 'call[[:space:]]+(ifix|dload|dpush|dadd|dmul|ddiv|dsub|float)([[:space:]]|$$)|l_f48_' fcast_const_a.asm; then rm -f fcast_const_a.asm; echo "$(RED)" `date +%H:%M:%S` " Test failure: runtime double helper for a constant cast $(RESET)" ; exit 1; fi; rm -f fcast_const_a.asm
	$(compile)
	$(runtest)

f16lit.bin: $(SOURCES) f16lit.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -I$(FRAMEWORK_DIR) -S f16lit.c -o f16lit_a.asm
	@if grep -Eq 'l_f48_|l_f64_|[[:space:]](dadd|dsub|dmul|ddiv|dload|dpush)([[:space:]]|$$)' f16lit_a.asm; then rm -f f16lit_a.asm; echo "$(RED)" `date +%H:%M:%S` " Test failure: double-tier helper used for _Float16 op literal $(RESET)" ; exit 1; fi; rm -f f16lit_a.asm
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -lmath16 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }


# Literal-only printf: runtime output equals the host's, and the calls became puts.
printfputs.bin: printfputs.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -I$(FRAMEWORK_DIR) $< -o $@
	@z88dk-ticks -w 300 $@ | grep -v '^Ticks' | sed '$$d' | diff - printfputs.expect || { echo "$(RED)" `date +%H:%M:%S` " Test failure: printfputs output $(RESET)" ; exit 1; }

printfputs_asm.bin: printfputs.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -I$(FRAMEWORK_DIR) -S $< -o printfputs.asm
	@test `grep -c 'call[[:space:]]*puts' printfputs.asm` -ge 4 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: no puts calls $(RESET)" ; exit 1; }
	@test `grep -c 'call[[:space:]]*printf' printfputs.asm` -le 14 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: printf calls not merged $(RESET)" ; exit 1; }
	@rm -f printfputs.asm

# A file whose only printf calls are literal-only gets puts; one that also prints with arguments keeps printf.
printfonly_asm.bin: printfonly.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -I$(FRAMEWORK_DIR) -S $< -o printfonly.asm
	@test `grep -c 'call[[:space:]]*puts' printfonly.asm` -ge 1 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: no puts call $(RESET)" ; exit 1; }
	@test `grep -c 'call[[:space:]]*printf' printfonly.asm` -eq 0 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: printf calls remain $(RESET)" ; exit 1; }
	@rm -f printfonly.asm

printfmixed_asm.bin: printfmixed.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -I$(FRAMEWORK_DIR) -S $< -o printfmixed.asm
	@test `grep -c 'call[[:space:]]*puts' printfmixed.asm` -eq 0 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: puts used with printf in the file $(RESET)" ; exit 1; }
	@rm -f printfmixed.asm

stkbase_asm.bin: stkbase.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -I$(FRAMEWORK_DIR) -S $< -o stkbase.asm
	@test `grep -cE 'ld[[:space:]]*(\(hl\),c|\(de\),a)' stkbase.asm` -ge 1 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the byte store is not ld (hl),c or ld (de),a $(RESET)" ; exit 1; }
	@rm -f stkbase.asm

deptr_lea_asm.bin: deptr_lea.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -I$(FRAMEWORK_DIR) -S $< -o deptr_lea.asm
	@test `grep -c 'ld[[:space:]]*(de),a' deptr_lea.asm` -ge 1 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the frame array walker is not held in DE $(RESET)" ; exit 1; }
	@rm -f deptr_lea.asm

# No index register on gbz80/vm1: the outer loop's byte counter must not take
# E and block the nested walker's DE home.
deptr_lea_gbvm_asm.ok: deptr_lea.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=gbz80 -I$(FRAMEWORK_DIR) -S $< -o deptr_lea_gbz80_asm.asm && tr -d '\r' < deptr_lea_gbz80_asm.asm > deptr_lea_gbz80_asm.lf && mv -f deptr_lea_gbz80_asm.lf deptr_lea_gbz80_asm.asm
	@awk '/^\._fill_nested$$/{p=1;next} /^\._/{p=0} p' deptr_lea_gbz80_asm.asm | grep -qE '^[[:space:]]+ld[[:space:]]+\(de\),a' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: gbz80 nested walker is not held in DE $(RESET)" ; exit 1; }
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=vm1 -I$(FRAMEWORK_DIR) -S $< -o deptr_lea_vm1_asm.asm && tr -d '\r' < deptr_lea_vm1_asm.asm > deptr_lea_vm1_asm.lf && mv -f deptr_lea_vm1_asm.lf deptr_lea_vm1_asm.asm
	@awk '/^\._fill_nested$$/{p=1;next} /^\._/{p=0} p' deptr_lea_vm1_asm.asm | grep -qE '^[[:space:]]+ld[[:space:]]+\(de\),a' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: vm1 nested walker is not held in DE $(RESET)" ; exit 1; }
	@rm -f deptr_lea_gbz80_asm.asm deptr_lea_vm1_asm.asm
	@touch $@

narrowop_r2ka_asm.ok: narrowop.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=rabbit -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o narrowop_r2ka_asm.asm && tr -d '\r' < narrowop_r2ka_asm.asm > narrowop_r2ka_asm.lf && mv -f narrowop_r2ka_asm.lf narrowop_r2ka_asm.asm
	@B=`awk '/^\._narrow_mix$$/ {p=1; print; next} p && /^; --- Start/ {exit} p' narrowop_r2ka_asm.asm`; \
	  test -n "$$B" || { echo "$(RED)" `date +%H:%M:%S` " Test failure: narrow_mix was not emitted $(RESET)" ; exit 1; }; \
	  echo "$$B" | grep -qE '^[[:space:]]+ld[[:space:]]+e,a' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: narrowed mask is not widened into DE $(RESET)" ; exit 1; }; \
	  N=`echo "$$B" | grep -cE '^[[:space:]]+ld[[:space:]]+\(sp\+0\),hl'`; \
	  test "$$N" = "2" || { echo "$(RED)" `date +%H:%M:%S` " Test failure: unexpected sp+0 stores in narrow_mix ($$N, expected 2) $(RESET)" ; exit 1; }
	@rm -f narrowop_r2ka_asm.asm
	@touch $@

shiftloop_asm.bin: shiftloop.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fframe-pointer -I$(FRAMEWORK_DIR) -S $< -o shiftloop.asm
	@B=`awk '/^L_.*_rb:/ {p=1} p && /^\._/ {p=0} p' shiftloop.asm | tr -d '\r'`; \
	  echo "$$B" | grep -qE '^[[:space:]]+ld[[:space:]]+a,e' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the shifted value is not read from the DE home $(RESET)" ; exit 1; }; \
	  echo "$$B" | grep -qE '^[[:space:]]+srl[[:space:]]+d' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the shifted value does not shift in place in DE $(RESET)" ; exit 1; }; \
	  ! echo "$$B" | grep -qE '^[[:space:]]+pop[[:space:]]+hl' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the loop-carried value is still parked $(RESET)" ; exit 1; }
	@rm -f shiftloop.asm

shiftloop_sp_asm.bin: shiftloop.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o shiftloop_sp.asm
	@B=`awk '/^L_.*_rb:/ {p=1} p && /^\._/ {p=0} p' shiftloop_sp.asm | tr -d '\r'`; \
	  echo "$$B" | grep -qE '^[[:space:]]+ld[[:space:]]+a,e' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the shifted value is not read from the DE home $(RESET)" ; exit 1; }; \
	  echo "$$B" | grep -qE '^[[:space:]]+srl[[:space:]]+d' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the shifted value does not shift in place in DE $(RESET)" ; exit 1; }; \
	  ! echo "$$B" | grep -qE '^[[:space:]]+pop[[:space:]]+hl' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the loop-carried value is still parked $(RESET)" ; exit 1; }
	@rm -f shiftloop_sp.asm

kernighan_asm.bin: kernighan.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fframe-pointer -I$(FRAMEWORK_DIR) -S $< -o kernighan.asm
	@B=`awk '/^L_.*_rb:/ {p=1} p && /^\._/ {p=0} p' kernighan.asm | tr -d '\r'`; \
	  echo "$$B" | grep -qE '^[[:space:]]+and[[:space:]]+l' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the bit-clear is not fused into DE/HL $(RESET)" ; exit 1; }; \
	  echo "$$B" | grep -qE '^[[:space:]]+ld[[:space:]]+e,a' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the bit-clear result is not written to E $(RESET)" ; exit 1; }; \
	  ! echo "$$B" | grep -qE '\(ix' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the bit-clear value is still in a slot $(RESET)" ; exit 1; }
	@rm -f kernighan.asm

kernighan_sp_asm.bin: kernighan.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fomit-frame-pointer -I$(FRAMEWORK_DIR) -S $< -o kernighan_sp.asm
	@B=`awk '/^L_.*_rb:/ {p=1} p && /^\._/ {p=0} p' kernighan_sp.asm | tr -d '\r'`; \
	  echo "$$B" | grep -qE '^[[:space:]]+and[[:space:]]+l' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the bit-clear is not fused into DE/HL $(RESET)" ; exit 1; }; \
	  echo "$$B" | grep -qE '^[[:space:]]+ld[[:space:]]+e,a' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the bit-clear result is not written to E $(RESET)" ; exit 1; }; \
	  ! echo "$$B" | grep -qE 'pop[[:space:]]+hl' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the loop-carried value is still parked $(RESET)" ; exit 1; }
	@rm -f kernighan_sp.asm

ivsrinit_asm.bin: ivsrinit.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fframe-pointer -I$(FRAMEWORK_DIR) -S $< -o ivsrinit.asm
	@B=`awk '/^\._idx_nested$$/ {p=1; print; next} p && /^; Function/ {exit} p' ivsrinit.asm | tr -d '\r'`; \
	  test -n "$$B" || { echo "$(RED)" `date +%H:%M:%S` " Test failure: idx_nested was not emitted $(RESET)" ; exit 1; }; \
	  ! echo "$$B" | grep -qE 'call[[:space:]]+l_mult' || { echo "$(RED)" `date +%H:%M:%S` " Test failure: the inner index multiply still calls the 16-bit multiply $(RESET)" ; exit 1; }
	@rm -f ivsrinit.asm

$(call longir,minclamp,std fp,-lm)
$(call longir,minclamp,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)

$(call longir,hlind,std fp,-lm)
$(call longir,hlind,8080 gbz80 r2ka ez80 8085 kc160 z180 r4k r2ka_fp ez80_fp kc160_fp z180_fp r4k_fp)

# [size-glong] --opt-code-size: a four-byte load through HL is `call l_glong`.
all:	sizeglong.bin
all:	sizeglong_os.bin sizeglong_os_fp.bin
$(call longir,sizeglong_os,8080 8085 r2ka z180 ez80 kc160 z80n gbz80,--opt-code-size --math32,sizeglong.c)

sizeglong.bin: $(SOURCES) sizeglong.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))   --math32 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

sizeglong_os.bin: $(SOURCES) sizeglong.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  --opt-code-size --math32 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

sizeglong_os_fp.bin: $(SOURCES) sizeglong.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  --opt-code-size -fframe-pointer --math32 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# [ez80-long-ihl] ez80 reads both words of a long through HL with ld rr,(hl).
$(call longir,sizeglong,ez80 ez80_fp,--math32)

# [ez80-shl-copy-de] ez80 sp mode copies the shifted word to DE instead of reloading it.

# [bswap] __builtin_bswap16/32 and intrinsic_swap_endian_16/32 are compiler operations.
all:	bswap.bin bswap_fp.bin
all:	bswap_os.bin
all:	bswap_keep.bin
$(call longir,bswap,8080 8085 gbz80 r2ka z180 ez80 ez80_fp kc160 z80n)

bswap.bin: $(SOURCES) bswap.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

bswap_fp.bin: $(SOURCES) bswap.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

bswap_os.bin: $(SOURCES) bswap.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) --opt-code-size -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

bswap_keep.bin: $(SOURCES) bswap.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=bswap-fuse -Cc--opt-disable=bswap-bc -Cc--opt-disable=bswap-fold -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }


# [strlenlit] strlen of a string literal is a constant.
all:	strlenlit.bin strlenlit_fp.bin strlenlit_r2ka.bin
all:	strlenlit_keep.bin
$(call longir,strlenlit,8080 gbz80 ez80 ez80_fp)

strlenlit.bin: $(SOURCES) strlenlit.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

strlenlit_fp.bin: $(SOURCES) strlenlit.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

strlenlit_keep.bin: $(SOURCES) strlenlit.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=strlen-fold -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

strlenlit_r2ka.bin: $(SOURCES) strlenlit.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=r2ka -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mr2ka $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# [fabsin] fabs and fabsf16 clear the sign bit in line for IEEE/MBF 32-bit and float16.
$(call longir,fabsin,std fp kc160 ez80_fp,-fp-mode=ieee --math16 --math32 -DHAVE_F16)
$(call longir,fabsin_mbf,std fp,--math-mbf32,fabsin.c)
$(call longir,fabsin,8085,--math32)
$(call longir,fabsin,gbz80 8080,-lm)
all:	fabsin_r2ka.bin
$(call longir,fabsin_keep,std,-Cc--opt-disable=fabs-inline -fp-mode=ieee --math16 --math32 -DHAVE_F16,fabsin.c)

fabsin_r2ka.bin: $(SOURCES) fabsin.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=rabbit -fframe-pointer --math32 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mr2ka $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# [fabsin] The 64-bit MBF library needs a BASIC ROM to run, so fabs of an MBF64 value is assembled only.
all:	fabsin_mbf64.o
all:	fabsin_mbf64_os.o

fabsin_mbf64.o: fabsin.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fp-mode=mbf64 -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) -c $< -o $@

fabsin_mbf64_os.o: fabsin.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fp-mode=mbf64 --opt-code-size -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) -c $< -o $@

# [hints] __builtin_expect, __builtin_assume and __builtin_unreachable.
all:	hints.bin hints_fp.bin
$(call longir,hints,8080 8085 gbz80 r2ka kc160 ez80_fp z80n)
all:	hints_keep.bin
all:	hints_os.bin

hints.bin: $(SOURCES) hints.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

hints_fp.bin: $(SOURCES) hints.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

hints_keep.bin: $(SOURCES) hints.c
	zcc +test -vn -Cc--opt-disable=switch-unreachable $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

hints_os.bin: $(SOURCES) hints.c
	zcc +test -vn --opt-code-size $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# [bswap64] __builtin_bswap64 and intrinsic_swap_word_32 (the 64-bit accumulator needs a z80-family CPU).
all:	bswap64.bin bswap64_fp.bin
$(call longir,bswap64,r2ka z180 ez80 ez80_fp kc160 z80n)

bswap64.bin: $(SOURCES) bswap64.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

bswap64_fp.bin: $(SOURCES) bswap64.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# [calleelong] __z88dk_callee with a long return: 8080/8085/vm1 callee cleanup, folded stack release, no dead result slot.
all:	calleelong.bin calleelong_fp.bin
$(call longir,calleelong,8080 8085 gbz80 r2ka z180 ez80 ez80_fp kc160 z80n vm1)
$(call longir,calleelong_os,std,--opt-code-size,calleelong.c)

calleelong.bin: $(SOURCES) calleelong.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

calleelong_fp.bin: $(SOURCES) calleelong.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

# [shiftconst] a constant shifted by a variable count.
all:	shiftconst.bin shiftconst_fp.bin
$(call longir,shiftconst,z80n z80n_fp 8080 r2ka)
all:	shiftconst_z80n_keep.bin

shiftconst.bin: $(SOURCES) shiftconst.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

shiftconst_fp.bin: $(SOURCES) shiftconst.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

shiftconst_z80n_keep.bin: $(SOURCES) shiftconst.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=z80n -Cc--opt-disable=shift-const-bsxa -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mz80n $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }


# [smallopts] byte store through a base already in HL; jp to ret after a conditional jp.
all:	smallopts.bin smallopts_fp.bin
$(call longir,smallopts,z80n 8080 gbz80 r2ka)
all:	smallopts_keep.bin

smallopts.bin: $(SOURCES) smallopts.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

smallopts_fp.bin: $(SOURCES) smallopts.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

smallopts_keep.bin: $(SOURCES) smallopts.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=st-byte-nostash -Cc--opt-disable=ret-thread-pair -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }


# [bswapmem] byte swap fused with word loads and stores; bitwise op between swaps; word RMW narrowing; constant stores.
all:	bswapmem.bin bswapmem_fp.bin
$(call longir,bswapmem,z80n z80n_fp 8080 8085 gbz80 r2ka ez80_fp z180)
all:	bswapmem_keep.bin

bswapmem.bin: $(SOURCES) bswapmem.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

bswapmem_fp.bin: $(SOURCES) bswapmem.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

bswapmem_keep.bin: $(SOURCES) bswapmem.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=bswap-load -Cc--opt-disable=bswap-store -Cc--opt-disable=rotl-bitop -Cc--opt-disable=rmw-narrow -Cc--opt-disable=cf-late -Cc--opt-disable=cf-st-sym -Cc--opt-disable=slot-long-ldir -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }


# [wideshr] a byte taken from a 32-bit right shift.
all:	wideshr.bin wideshr_fp.bin
$(call longir,wideshr,z80n 8080 8085 gbz80 r2ka ez80_fp z180)

wideshr.bin: $(SOURCES) wideshr.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

wideshr_fp.bin: $(SOURCES) wideshr.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }


# [symwalk] constant stores to nearby bytes of one global.
all:	symwalk.bin symwalk_fp.bin
$(call longir,symwalk,z80n 8080 8085 gbz80 r2ka ez80_fp z180)
all:	symwalk_keep.bin

symwalk.bin: $(SOURCES) symwalk.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

symwalk_fp.bin: $(SOURCES) symwalk.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

symwalk_keep.bin: $(SOURCES) symwalk.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=sym-addr-walk -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }


# [framereset] argument cleanup before the frame reset.
all:	framereset.bin framereset_fp.bin
$(call longir,framereset,z80n_fp 8080 gbz80 r2ka_fp ez80_fp z180_fp kc160_fp)

framereset.bin: $(SOURCES) framereset.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

framereset_fp.bin: $(SOURCES) framereset.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }


# [rmwglobal] byte read-modify-write of a global through one HL address.
all:	rmwglobal.bin rmwglobal_fp.bin
$(call longir,rmwglobal,z80n z80n_fp 8080 8085 gbz80 r2ka ez80_fp z180)
all:	rmwglobal_keep.bin

rmwglobal.bin: $(SOURCES) rmwglobal.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

rmwglobal_fp.bin: $(SOURCES) rmwglobal.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

rmwglobal_keep.bin: $(SOURCES) rmwglobal.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=rmw-hl -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }


# [stackpark] word temps with several readers parked on the stack.
all:	stackpark.bin stackpark_fp.bin
$(call longir,stackpark,z80n z180 8080 8085 gbz80 r2ka vm1)
all:	stackpark_keep.bin

stackpark.bin: $(SOURCES) stackpark.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER))  -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

stackpark_fp.bin: $(SOURCES) stackpark.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

stackpark_keep.bin: $(SOURCES) stackpark.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=stack-spill-multi -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

$(call longir,fcdeadframe,std fp 8080 8085 gbz80 z180 ez80 r2ka r4k kc160 z80n z180_fp ez80_fp r2ka_fp r4k_fp kc160_fp z80n_fp)

# [dbgfastcall4] -debug: the frame helper must preserve DE across a 4-byte fastcall parameter (gbz80 clobbered it).
$(call longir,dbgfastcall4,std 8080 8085 gbz80,-debug -lm)

$(call longir,gbleastore,std fp gbz80 8080 8085)

# [ixblockcopy] inlined memcpy/strcpy result in an IX frame without sp-flip (copt #FRC must keep `pop bc` before `ld hl,bc`).
all:	ixblockcopy.bin ixblockcopy_z180.bin ixblockcopy_z80n.bin ixblockcopy_ez80.bin ixblockcopy_8080.bin ixblockcopy_gbz80.bin

ixblockcopy.bin: $(SOURCES) ixblockcopy.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -fframe-pointer -Cc--opt-disable=sp-flip -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mz80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

ixblockcopy_z180.bin: $(SOURCES) ixblockcopy.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=z180 -fframe-pointer -Cc--opt-disable=sp-flip -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mz180 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

ixblockcopy_z80n.bin: $(SOURCES) ixblockcopy.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=z80n -fframe-pointer -Cc--opt-disable=sp-flip -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mz80n $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

ixblockcopy_ez80.bin: $(SOURCES) ixblockcopy.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=ez80_z80 -fframe-pointer -Cc--opt-disable=sp-flip -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mez80_z80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

ixblockcopy_8080.bin: $(SOURCES) ixblockcopy.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=8080 -fframe-pointer -Cc--opt-disable=sp-flip -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -m8080 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }

ixblockcopy_gbz80.bin: $(SOURCES) ixblockcopy.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -clib=gbz80 -fframe-pointer -Cc--opt-disable=sp-flip -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE) -mgbz80 $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
# [shl-copy-de] same decision in both lazy-spill passes (`(int)l * 3`); the rung is off on 8085, kc160, rabbit.
$(call longir,shlcopy2pass,std fp z180 z80n r800 8080 gbz80 8085 kc160 r2ka z180_fp z80n_fp r800_fp kc160_fp r2ka_fp)
all:	shlcopy2pass_ez80_z80.bin

shlcopy2pass_ez80_z80.bin: $(SOURCES) shlcopy2pass.c
	$(compile_ez80_z80)
	$(runtest_ez80_z80)




# The trip counts the compiler works out for the loops in triploops.c.
triploops_trips.bin: triploops.c
	IR_SPFLIP_LOG=1 zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) $(FPFLAG) -I$(FRAMEWORK_DIR) -S $< -o triploops_trips.asm 2> triploops_trips.log
	@sort -u triploops_trips.log | grep 'SPFLIP-TRIPS cnt_' | sed 's/ bb[0-9]*//' | sort > triploops_trips.got
	@printf 'SPFLIP-TRIPS cnt_down trips=10\nSPFLIP-TRIPS cnt_early trips=8\nSPFLIP-TRIPS cnt_for trips=100\nSPFLIP-TRIPS cnt_nested trips=3\nSPFLIP-TRIPS cnt_nested trips=50\n' | diff - triploops_trips.got || { echo "$(RED)" `date +%H:%M:%S` " Test failure: loop trip counts $(RESET)" ; exit 1; }
	@touch $@

# On the eZ80 the T-state estimate must take the sp form of the chase-loop function.
chaseflip_ez80_fp.bin: chaseflip.c
	IR_SPFLIP_LOG=1 zcc +test -vn -clib=ez80_z80 $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fframe-pointer -I$(FRAMEWORK_DIR) -S $< -o chaseflip_ez80_fp.asm 2> chaseflip_ez80_fp.log
	@grep -q 'SPFLIP: list_walk flipped to sp' chaseflip_ez80_fp.log || { echo "$(RED)" `date +%H:%M:%S` " Test failure: list_walk not flipped to sp $(RESET)" ; exit 1; }
	@touch $@

# Statement __critical. r2ka is the rabbit clib. One row covers that CPU.
$(call longir,critstmt,std fp 8085 8080 gbz80 vm1 r2ka z80n kc160 r800 r2ka_fp z80n_fp kc160_fp r800_fp)
$(call longir,critstmt_sep,std 8085 fp,,critsep_fn.c critsep_main.c)
all:	critisr.bin critisr_fp.bin critisr_r2ka.bin critisr_z80n.bin
all:	critisr_kc160.bin critisr_r800.bin
all:	critisr_8080.bin critisr_8085.bin critisr_gbz80.bin critisr_vm1.bin
all:	critisr_frame_8080.ok critisr_frame_8085.ok
all:	critisr_frame_gbz80.ok
all:	critisr_frame_vm1.ok
all:	critoff.bin critoff_8085.bin critoff_8080.bin
all:	critoff_gbz80.bin critoff_vm1.bin critoff_r2ka.bin
all:	critstmt_nest_z80.ok
all:	critstmt_nest_8080.ok
all:	critstmt_nest_gbz80.ok
all:	critstmt_nest_r2ka.ok
all:	critstmt_nest_vm1.ok
all:	crithelp.ok

critisr.bin: critisr.c
	$(compile)
	$(runtest)

critisr_fp.bin: critisr.c
	$(call compile,-Cc-fframe-pointer)
	$(runtest)

critisr_r2ka.bin: critisr.c
	$(call compile_r2ka,)
	$(runtest_r2ka)

critisr_z80n.bin: critisr.c
	$(call compile_z80n,)
	$(runtest_z80n)

critisr_kc160.bin: critisr.c
	$(call compile_kc160,)
	$(runtest_kc160)

critisr_r800.bin: critisr.c
	$(call compile_r800,)
	$(runtest_r800)

# Handlers are linked and not called. The frame check is the listing.
critisr_8080.bin: critisr.c
	$(call compile_8080,)
	$(runtest_8080)

critisr_8085.bin: critisr.c
	$(call compile_8085,)
	$(runtest_8085)

critisr_gbz80.bin: critisr.c
	$(call compile_gbz80,)
	$(runtest_gbz80)

critisr_vm1.bin: critisr.c
	$(call compile_vm1,)
	$(runtest_vm1)

# 8080, 8085 and VM1 save AF BC DE HL and return with ret.
# gbz80 does the same save. A maskable handler returns with reti.
critisr_frame_8080.asm: critisr.c
	zcc +test -vn -compiler=80cc -clib=8080 -I$(FRAMEWORK_DIR) -S $< -o $@

critisr_frame_8085.asm: critisr.c
	zcc +test -vn -compiler=80cc -clib=8085 -I$(FRAMEWORK_DIR) -S $< -o $@

critisr_frame_gbz80.asm: critisr.c
	zcc +test -vn -compiler=80cc -clib=gbz80 -I$(FRAMEWORK_DIR) -S $< -o $@

critisr_frame_vm1.asm: critisr.c
	zcc +test -vn -compiler=80cc -clib=vm1 -I$(FRAMEWORK_DIR) -S $< -o $@

critisr_frame_8080.ok: critisr_frame_8080.asm
	@awk 'BEGIN { p = 1 } /^\._main[[:space:]]*$$/ { p = 0 } p { print }' $< > $<.body
	@test $$(grep -c -E '[[:space:]]ix|[[:space:]]iy|reti|retn' $<.body) -eq 0
	@test $$(grep -c -E '^[[:space:]]*di([[:space:]]|$$)' $<.body) -eq 1
	@test $$(grep -c -E '^[[:space:]]*ei([[:space:]]|$$)' $<.body) -eq 4
	@test $$(grep -c -E '^[[:space:]]*ret([[:space:]]|$$)' $<.body) -eq 4
	@rm -f $<.body
	@touch $@

critisr_frame_8085.ok: critisr_frame_8085.asm
	@awk 'BEGIN { p = 1 } /^\._main[[:space:]]*$$/ { p = 0 } p { print }' $< > $<.body
	@test $$(grep -c -E '[[:space:]]ix|[[:space:]]iy|reti|retn' $<.body) -eq 0
	@test $$(grep -c -E '^[[:space:]]*di([[:space:]]|$$)' $<.body) -eq 0
	@test $$(grep -c -E '^[[:space:]]*ei([[:space:]]|$$)' $<.body) -eq 3
	@test $$(grep -c -E '^[[:space:]]*ret([[:space:]]|$$)' $<.body) -eq 4
	@test $$(grep -c 'call[[:space:]]*l_push_di' $<.body) -eq 3
	@test $$(grep -c 'call[[:space:]]*l_pop_ei' $<.body) -eq 3
	@rm -f $<.body
	@touch $@

critisr_frame_gbz80.ok: critisr_frame_gbz80.asm
	@awk 'BEGIN { p = 1 } /^\._main[[:space:]]*$$/ { p = 0 } p { print }' $< > $<.body
	@test $$(grep -c -E '[[:space:]]ix|[[:space:]]iy|retn' $<.body) -eq 0
	@test $$(grep -c -E '^[[:space:]]*di([[:space:]]|$$)' $<.body) -eq 1
	@test $$(grep -c -E '^[[:space:]]*ei([[:space:]]|$$)' $<.body) -eq 4
	@test $$(grep -c -E '^[[:space:]]*reti([[:space:]]|$$)' $<.body) -eq 3
	@test $$(grep -c -E '^[[:space:]]*ret([[:space:]]|$$)' $<.body) -eq 1
	@rm -f $<.body
	@touch $@

critisr_frame_vm1.ok: critisr_frame_vm1.asm
	@awk 'BEGIN { p = 1 } /^\._main[[:space:]]*$$/ { p = 0 } p { print }' $< > $<.body
	@test $$(grep -c -E '[[:space:]]ix|[[:space:]]iy|reti|retn' $<.body) -eq 0
	@test $$(grep -c -E '^[[:space:]]*di([[:space:]]|$$)' $<.body) -eq 1
	@test $$(grep -c -E '^[[:space:]]*ei([[:space:]]|$$)' $<.body) -eq 4
	@test $$(grep -c -E '^[[:space:]]*ret([[:space:]]|$$)' $<.body) -eq 4
	@rm -f $<.body
	@touch $@

# The parameter comment matches the load. Save CPUs keep the word.
# 8080, gbz80, VM1 and Rabbit do not.
# Each row writes its own listing. A shared name races under make -j.
define critoff_listing
	zcc +test -vn -compiler=80cc -Cc-fomit-frame-pointer $(1) -S critoff.c -o $@.lst
	@grep -q "parameter 'int n' at sp+$(2) size(2)" $@.lst
	@rm -f $@.lst
endef

critoff.bin: critoff.c
	$(call critoff_listing,,4)
	$(compile)
	$(runtest)

critoff_8085.bin: critoff.c
	$(call critoff_listing,-clib=8085,4)
	$(call compile_8085,)
	$(runtest_8085)

critoff_8080.bin: critoff.c
	$(call critoff_listing,-clib=8080,2)
	$(call compile_8080,)
	$(runtest_8080)

critoff_gbz80.bin: critoff.c
	$(call critoff_listing,-clib=gbz80,2)
	$(call compile_gbz80,)
	$(runtest_gbz80)

critoff_vm1.bin: critoff.c
	$(call critoff_listing,-clib=vm1,2)
	$(call compile_vm1,)
	$(runtest_vm1)

critoff_r2ka.bin: critoff.c
	$(call critoff_listing,-clib=rabbit,2)
	$(call compile_r2ka,)
	$(runtest_r2ka)

# One di/ei or ipset/ipres in nestcrit on a flagless CPU. Two helper
# pairs on a save CPU. The count is the body of _nestcrit only.
critstmt_nest_z80.asm: critstmt.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@

critstmt_nest_8080.asm: critstmt.c
	zcc +test -vn -compiler=80cc -clib=8080 -I$(FRAMEWORK_DIR) -S $< -o $@

critstmt_nest_gbz80.asm: critstmt.c
	zcc +test -vn -compiler=80cc -clib=gbz80 -I$(FRAMEWORK_DIR) -S $< -o $@

critstmt_nest_r2ka.asm: critstmt.c
	zcc +test -vn -compiler=80cc -clib=rabbit -I$(FRAMEWORK_DIR) -S $< -o $@

critstmt_nest_vm1.asm: critstmt.c
	zcc +test -vn -compiler=80cc -clib=vm1 -I$(FRAMEWORK_DIR) -S $< -o $@

critstmt_nest_z80.ok: critstmt_nest_z80.asm
	@awk 'BEGIN { p = 0 } /^\._nestcrit[[:space:]]*$$/ { p = 1; next } p && /^\._/ { exit } p { print }' $< > $<.body
	@test $$(grep -c 'call[[:space:]]*l_push_di' $<.body) -eq 2
	@test $$(grep -c 'call[[:space:]]*l_pop_ei' $<.body) -eq 2
	@rm -f $<.body
	@touch $@

critstmt_nest_8080.ok: critstmt_nest_8080.asm
	@awk 'BEGIN { p = 0 } /^\._nestcrit[[:space:]]*$$/ { p = 1; next } p && /^\._/ { exit } p { print }' $< > $<.body
	@test $$(grep -c -E '^[[:space:]]*di([[:space:]]|$$)' $<.body) -eq 1
	@test $$(grep -c -E '^[[:space:]]*ei([[:space:]]|$$)' $<.body) -eq 1
	@rm -f $<.body
	@touch $@

critstmt_nest_gbz80.ok: critstmt_nest_gbz80.asm
	@awk 'BEGIN { p = 0 } /^\._nestcrit[[:space:]]*$$/ { p = 1; next } p && /^\._/ { exit } p { print }' $< > $<.body
	@test $$(grep -c -E '^[[:space:]]*di([[:space:]]|$$)' $<.body) -eq 1
	@test $$(grep -c -E '^[[:space:]]*ei([[:space:]]|$$)' $<.body) -eq 1
	@rm -f $<.body
	@touch $@

critstmt_nest_r2ka.ok: critstmt_nest_r2ka.asm
	@awk 'BEGIN { p = 0 } /^\._nestcrit[[:space:]]*$$/ { p = 1; next } p && /^\._/ { exit } p { print }' $< > $<.body
	@test $$(grep -c -E '^[[:space:]]*ipset[[:space:]]+3' $<.body) -eq 1
	@test $$(grep -c -E '^[[:space:]]*ipres([[:space:]]|$$)' $<.body) -eq 1
	@rm -f $<.body
	@touch $@

critstmt_nest_vm1.ok: critstmt_nest_vm1.asm
	@awk 'BEGIN { p = 0 } /^\._nestcrit[[:space:]]*$$/ { p = 1; next } p && /^\._/ { exit } p { print }' $< > $<.body
	@test $$(grep -c -E '^[[:space:]]*di([[:space:]]|$$)' $<.body) -eq 1
	@test $$(grep -c -E '^[[:space:]]*ei([[:space:]]|$$)' $<.body) -eq 1
	@rm -f $<.body
	@touch $@

# l_push_di and l_pop_ei restore DE, HL, IX and IY.
# The 8085 bodies also rewrite BC. op_clobbers relies on this.
crithelp.ok: crithelp.awk \
		../../../libsrc/arch/z80/z80/asm_z80_push_di.asm \
		../../../libsrc/arch/z80/z80/asm_z80_pop_ei.asm \
		../../../libsrc/arch/z180/z180/asm_z180_push_di.asm \
		../../../libsrc/arch/z180/z180/asm_z180_pop_ei.asm \
		../../../libsrc/arch/8085/8085/asm_8085_push_di.asm \
		../../../libsrc/arch/8085/8085/asm_8085_pop_ei.asm
	@rm -rf crithelp_lst
	@mkdir -p crithelp_lst/z80 crithelp_lst/ez80_z80 crithelp_lst/r2ka \
		crithelp_lst/z180 crithelp_lst/8085
	@cp ../../../libsrc/arch/z80/z80/asm_z80_push_di.asm \
		../../../libsrc/arch/z80/z80/asm_z80_pop_ei.asm crithelp_lst/z80/
	@cp ../../../libsrc/arch/z80/z80/asm_z80_push_di.asm \
		../../../libsrc/arch/z80/z80/asm_z80_pop_ei.asm crithelp_lst/ez80_z80/
	@cp ../../../libsrc/arch/z80/z80/asm_z80_push_di.asm \
		../../../libsrc/arch/z80/z80/asm_z80_pop_ei.asm crithelp_lst/r2ka/
	@cp ../../../libsrc/arch/z180/z180/asm_z180_push_di.asm \
		../../../libsrc/arch/z180/z180/asm_z180_pop_ei.asm crithelp_lst/z180/
	@cp ../../../libsrc/arch/8085/8085/asm_8085_push_di.asm \
		../../../libsrc/arch/8085/8085/asm_8085_pop_ei.asm crithelp_lst/8085/
	cd crithelp_lst/z80 && z88dk-z80asm -mz80 -I../../../../../libsrc/classic -l \
		asm_z80_push_di.asm
	cd crithelp_lst/z80 && z88dk-z80asm -mz80 -I../../../../../libsrc/classic -l \
		asm_z80_pop_ei.asm
	cd crithelp_lst/ez80_z80 && z88dk-z80asm -mez80_z80 -I../../../../../libsrc/classic -l \
		asm_z80_push_di.asm
	cd crithelp_lst/ez80_z80 && z88dk-z80asm -mez80_z80 -I../../../../../libsrc/classic -l \
		asm_z80_pop_ei.asm
	cd crithelp_lst/r2ka && z88dk-z80asm -mr2ka -I../../../../../libsrc/classic -l \
		asm_z80_push_di.asm
	cd crithelp_lst/r2ka && z88dk-z80asm -mr2ka -I../../../../../libsrc/classic -l \
		asm_z80_pop_ei.asm
	cd crithelp_lst/z180 && z88dk-z80asm -mz180 -l asm_z180_push_di.asm
	cd crithelp_lst/z180 && z88dk-z80asm -mz180 -l asm_z180_pop_ei.asm
	cd crithelp_lst/8085 && z88dk-z80asm -m8085 -l asm_8085_push_di.asm
	cd crithelp_lst/8085 && z88dk-z80asm -m8085 -l asm_8085_pop_ei.asm
	awk -f crithelp.awk crithelp_lst/*/*.lis
	@rm -rf crithelp_lst
	@touch $@

$(call longir,llops,std fp 8080 8085 vm1 gbz80)





$(call longir,c23,std fp 8080 gbz80,-lm)
$(call longir,constnamed,std fp 8080 8085 gbz80,-lm)
$(call longir,parens,std fp 8080 8085 gbz80,-lm)
$(call longir,structternary,std fp 8080 8085 gbz80,-lm)
$(call longir,commasubscript,std fp 8080 8085 gbz80,-lm)
$(call longir,commalval,std fp 8080 8085 gbz80,-lm)
$(call longir,boolnorm,std fp 8080 8085 gbz80,-lm)
$(call longir,mainfold,std fp 8080 8085 gbz80)
$(call longir,loopstack,std fp 8080 8085 gbz80)
$(call longir,symlong,std gbz80)
$(call longir,symlong_bad,std gbz80)
$(call longir,symbound,std 8080 8085 gbz80)
$(call longir,derivedname,std 8080 8085 gbz80)
$(call longir,caststor,std 8080 8085 gbz80)
$(call longir,namedreg,std 8080 8085 gbz80)
$(call longir,mainfall,std fp 8080 8085 gbz80)
$(call longir,funcforge,std fp 8080 8085 gbz80)
$(call longir,storlate,std fp 8080 8085 gbz80)
$(call longir,kwident,std fp 8080 8085 gbz80)
$(call longir,densestore,std fp 8080 8085 gbz80)
$(call longir,mllocal,std fp 8080 8085 gbz80)

# z88dk-80cc's own preprocessor must see the same __STDC_VERSION__ as zcc.
.PHONY: test_directstd
all: test_directstd
test_directstd: directstd.c
	z88dk-80cc -mz80 -DEXPECT_STD=202311L directstd.c -o directstd_def.asm
	z88dk-80cc -mz80 --std=c89 -DEXPECT_STD=199901L directstd.c -o directstd_c89.asm
	z88dk-80cc -mz80 --std=c99 -DEXPECT_STD=199901L directstd.c -o directstd_c99.asm
	z88dk-80cc -mz80 --std=c11 -DEXPECT_STD=201112L directstd.c -o directstd_c11.asm
	z88dk-80cc -mz80 --std=c17 -DEXPECT_STD=201710L directstd.c -o directstd_c17.asm
	z88dk-80cc -mz80 --std=c23 -DEXPECT_STD=202311L directstd.c -o directstd_c23.asm
	z88dk-80cc -mz80 --std=c2y -DEXPECT_STD=202400L directstd.c -o directstd_c2y.asm
	rm -f directstd_def.asm directstd_c89.asm directstd_c99.asm directstd_c11.asm directstd_c17.asm directstd_c23.asm directstd_c2y.asm
$(call longir,inlinespec,std fp 8080 8085 gbz80,-lm)

# The attribute spellings must compile to exactly the keyword spellings
all:	c23attr_asm.bin
c23attr_asm.bin: c23attr_kw.c c23attr_at.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -S c23attr_kw.c -o c23attr_kw.asm
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -S c23attr_at.c -o c23attr_at.asm
	@grep -v 'compile time\|c23attr' c23attr_kw.asm > c23attr_kw.cmp; grep -v 'compile time\|c23attr' c23attr_at.asm > c23attr_at.cmp; if ! diff c23attr_kw.cmp c23attr_at.cmp >/dev/null; then echo "$(RED)" `date +%H:%M:%S` " Test failure: attribute spelling differs from keyword spelling $(RESET)" ; exit 1; fi
	@rm -f c23attr_kw.asm c23attr_at.asm c23attr_kw.cmp c23attr_at.cmp

# --no-c23 gives old code its identifiers back; a typedef bool also works by default
all:	c23off.bin
c23off.bin: c23off.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--no-c23 -S c23off.c -o c23off.asm
	@rm -f c23off.asm
$(call longir,c99ext,std fp 8080 gbz80,-lm)
$(call longir,designated,std fp 8080 gbz80 r2ka z180,-lm)
$(call longir,structinit,std fp 8080 gbz80 r2ka z180,-lm)
$(call longir,complit,std fp 8080 gbz80 r2ka z180,-lm)
$(call longir,preproc,std fp 8080 gbz80,-lm)
$(call longir,ppfeatures,std fp 8080 gbz80 r4k ez80,-lm)
$(call longir,stdheaders,std fp 8080 gbz80 r4k ez80,-lm)
$(call longir,countof,std fp 8080 gbz80 r4k ez80,-lm)
$(call longir,cext,std fp 8080 gbz80 r4k ez80,-lm)
$(call longir,generic,std fp 8080 gbz80 r4k ez80,-lm)
$(call longir,utf8id,std fp 8080 gbz80 r4k ez80,-lm)
# The assembler takes ASCII names only: the generated assembly holds no byte above 0x7f.
all: utf8id_ascii.ok
utf8id_ascii.ok: utf8id.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o utf8id_ascii.asm
	@test $$(LC_ALL=C tr -d '\11\12\15\40-\176' < utf8id_ascii.asm | wc -c) -eq 0 || { echo "utf8id: non-ASCII bytes in the assembly"; exit 1; }
	@touch $@
# --reject=<feature or group> turns a feature away with an error that names the option;
# without it, or with an unrelated name, the feature compiles.
all: cext_reject.ok
cext_reject.ok: cext_reject.c
	@for t in case-ranges:gnu elvis:gnu hex-float:c99 octal-prefix:c2y delimited-escapes:c2y countof:c2y selection-declarations:c2y named-loops:c2y utf8-identifiers:c23 kr-definition:removed-in-c23 empty-parameter-list:removed-in-c23; do \
	  name=$${t%%:*}; group=$${t##*:}; def=T_$$(echo $$name | tr 'a-z-' 'A-Z_'); \
	  zcc +test -vn -compiler=80cc -D$$def -c $< -o cext_reject.o >/dev/null 2>&1 || { echo "$$name does not compile by default"; exit 1; }; \
	  zcc +test -vn -compiler=80cc -D$$def -Cc--reject=unrelated -c $< -o cext_reject.o >/dev/null 2>&1 || { echo "$$name rejected by an unrelated name"; exit 1; }; \
	  for r in $$name all $$group; do \
	    [ $$r = c99 ] && continue; \
	    out=$$(zcc +test -vn -compiler=80cc -D$$def -Cc--reject=$$r -c $< -o cext_reject.o 2>&1); \
	    echo "$$out" | grep -q 'is not accepted (--reject=' || { echo "$$name not rejected by --reject=$$r"; exit 1; }; \
	  done; \
	done
	@rm -f cext_reject.o
	@touch $@
# -std= is a ceiling: a feature from a later standard is turned away, as --reject would, and the error names the --std.
# The C2y features are accepted by default and with -std=c2y, and turned away by -std=c23 and anything older; the C23 one
# is turned away by -std=c17 and accepted by -std=c23.
all: std_ceiling.ok
std_ceiling.ok: cext_reject.c
	@for f in octal-prefix delimited-escapes countof selection-declarations named-loops; do \
	  def=T_$$(echo $$f | tr 'a-z-' 'A-Z_'); \
	  for s in c2y; do \
	    zcc +test -vn -compiler=80cc -std=$$s -D$$def -c $< -o std_ceiling.o >/dev/null 2>&1 || { echo "$$f not accepted by -std=$$s"; exit 1; }; \
	  done; \
	  for s in c23 c17 c11 c99; do \
	    out=$$(zcc +test -vn -compiler=80cc -std=$$s -D$$def -c $< -o std_ceiling.o 2>&1); \
	    echo "$$out" | grep -q "is not accepted (--std=$$s)" || { echo "$$f not rejected by -std=$$s: $$out"; exit 1; }; \
	  done; \
	done
	@out=$$(zcc +test -vn -compiler=80cc -std=gnu23 -DT_OCTAL_PREFIX -c $< -o std_ceiling.o 2>&1); \
	  echo "$$out" | grep -q "is not accepted (--std=" || { echo "octal-prefix not rejected by -std=gnu23: $$out"; exit 1; }
	@zcc +test -vn -compiler=80cc -std=c23 -DT_UTF8_IDENTIFIERS -c $< -o std_ceiling.o >/dev/null 2>&1 || { echo "utf8-identifiers not accepted by -std=c23"; exit 1; }
	@for s in c17 c11; do \
	  out=$$(zcc +test -vn -compiler=80cc -std=$$s -DT_UTF8_IDENTIFIERS -c $< -o std_ceiling.o 2>&1); \
	  echo "$$out" | grep -q "is not accepted (--std=$$s)" || { echo "utf8-identifiers not rejected by -std=$$s: $$out"; exit 1; }; \
	done
	@zcc +test -vn -compiler=80cc -std=c23 -DT_ELVIS -c $< -o std_ceiling.o >/dev/null 2>&1 || { echo "-std=c23 rejects a GNU extension"; exit 1; }
	@rm -f std_ceiling.o
	@touch $@
# N3833 (const integers as named constants) is a c2y feature: --reject=c2y turns it off, and a const integer is an ordinary object again and
# cannot size a file-scope array; an explicit constexpr is not affected.
all: constnamed_reject.ok
constnamed_reject.ok: constnamed_reject.c
	@zcc +test -vn -compiler=80cc -DT_IMPLICIT -c $< -o constnamed_reject.o >/dev/null 2>&1 || { echo "constnamed: the implicit rule does not work by default"; exit 1; }
	@zcc +test -vn -compiler=80cc -DT_IMPLICIT -Cc--reject=unrelated -c $< -o constnamed_reject.o >/dev/null 2>&1 || { echo "constnamed: turned off by an unrelated name"; exit 1; }
	@zcc +test -vn -compiler=80cc -std=c2y -DT_IMPLICIT -c $< -o constnamed_reject.o >/dev/null 2>&1 || { echo "constnamed: -std=c2y turns the implicit rule off"; exit 1; }
	@out=$$(zcc +test -vn -compiler=80cc -std=c23 -DT_IMPLICIT -c $< -o constnamed_reject.o 2>&1) && { echo "constnamed: -std=c23 does not turn the implicit rule off"; exit 1; }; \
	  echo "$$out" | grep -q 'variable length arrays and variably modified types are not supported' || { echo "constnamed: -std=c23 failed for another reason: $$out"; exit 1; }
	@zcc +test -vn -compiler=80cc -std=c23 -DT_EXPLICIT -c $< -o constnamed_reject.o >/dev/null 2>&1 || { echo "constnamed: -std=c23 broke an explicit constexpr"; exit 1; }
	@for r in c2y all; do \
	  out=$$(zcc +test -vn -compiler=80cc -DT_IMPLICIT -Cc--reject=$$r -c $< -o constnamed_reject.o 2>&1) && { echo "constnamed: --reject=$$r does not turn the implicit rule off"; exit 1; }; \
	  echo "$$out" | grep -q 'variable length arrays and variably modified types are not supported' || { echo "constnamed: --reject=$$r failed for another reason: $$out"; exit 1; }; \
	  zcc +test -vn -compiler=80cc -DT_EXPLICIT -Cc--reject=$$r -c $< -o constnamed_reject.o >/dev/null 2>&1 || { echo "constnamed: --reject=$$r broke an explicit constexpr"; exit 1; }; \
	done
	@rm -f constnamed_reject.o
	@touch $@
all: ptrwarn.ok
ptrwarn.ok: ptrwarn.c
	@n=`zcc +test -vn -compiler=80cc -c $< -o ptrwarn.o 2>&1 | grep -c 'incompatible-pointer-types'`; \
	[ $$n = 0 ] || { echo "ptrwarn: $$n warnings for valid code"; exit 1; }
	@n=`zcc +test -vn -compiler=80cc -DBAD -c $< -o ptrwarn.o 2>&1 | grep -c 'incompatible-pointer-types'`; \
	[ $$n = 17 ] || { echo "ptrwarn: $$n warnings, not 17"; exit 1; }
	@touch $@
all: cforms_reject.ok
cforms_reject.ok: cforms_reject.c
	@zcc +test -vn -compiler=80cc -c $< -o cforms_reject.o >/dev/null 2>&1 || { echo "cforms_reject: the default does not compile"; exit 1; }
	@for t in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21; do \
	  zcc +test -vn -compiler=80cc -DBAD=$$t -c $< -o cforms_reject.o >/dev/null 2>&1 && { echo "cforms_reject: $$t compiles but must not"; exit 1; }; \
	done; true
	@n=`zcc +test -vn -compiler=80cc -DWIDEARGS -c $< -o cforms_reject.o 2>&1 | grep -c 'Converting type'`; \
	[ $$n = 4 ] || { echo "cforms_reject: $$n warnings for wide arguments, not 4"; exit 1; }
	@rm -f cforms_reject.o
	@touch $@
all: addrinit_reject.ok
addrinit_reject.ok: addrinit_reject.c
	@zcc +test -vn -compiler=80cc -c $< -o addrinit_reject.o >/dev/null 2>&1 || { echo "addrinit_reject: the default does not compile"; exit 1; }
	@for t in 'p' 'p+1' '&p[2]' 's.z' 'x' 'sp->v' '&sp->n' 's' '(int *)s'; do \
	  out=$$(zcc +test -vn -compiler=80cc "-DBAD=$$t" -c $< -o addrinit_reject.o 2>&1) && { echo "addrinit_reject: $$t compiles but must not"; exit 1; }; \
	  echo "$$out" | grep -q 'not a compile-time constant' || { echo "addrinit_reject: $$t failed for another reason: $$out"; exit 1; }; \
	done
	@rm -f addrinit_reject.o
	@touch $@
# volread_asm: count the accesses to a volatile in each function, `name_N`, and check
# that each wait is still a loop. See the comment in the source. The gameboy loads
# a pointer variable, a word and a long through HL, so those are not counted there.
VOLREAD = volread_z80 volread_z80fp volread_z80o3 volread_8080 volread_gbz80
volread_z80.asm:   VRF = -Cc-fomit-frame-pointer
volread_z80fp.asm: VRF = -Cc-fframe-pointer
volread_z80o3.asm: VRF = -O3
volread_8080.asm:  VRF = -clib=8080
volread_gbz80.asm: VRF = -clib=gbz80
$(addsuffix .asm,$(VOLREAD)): volread_asm.c
	zcc +test -vn -compiler=80cc $(VRF) -a $< -o $@
$(addsuffix .ok,$(VOLREAD)): %.ok: %.asm
	@awk 'function check(  want) { \
	    if (fn == "") return; \
	    seen++; want = fn; sub(/.*_/, "", want); \
	    if (n != want + 0 && !("$*" ~ /gbz80/ && fn ~ /^reg.*(ptr|drop|over)|^(read|write)_(word|long)/)) { print "$<: " fn " has " n " accesses"; bad = 1 } \
	    if (fn ~ /wait/ && !loop) { print "$<: " fn " is not a loop"; bad = 1 } } \
	  /^\._/ { check(); fn = $$1 ~ /^\._(wait|read|write|reg)_/ ? substr($$1, 3) : ""; n = loop = 0; split("", lab); next } \
	  fn == "" { next } \
	  /^L_.*:/ { sub(/:.*/, "", $$1); lab[$$1] = 1; next } \
	  !/^\t[a-z]+\t/ || /^\tdef/ { next } \
	  fn ~ /^reg/ ? /\((hl|bc|de)\+?\)/ : /_(fr|fb|fl|nq|fp|rt|rs|rm|va|port)([^a-z]|$$)/ { n++ } \
	  $$1 ~ /^(jp|jr|djnz)$$/ { t = $$2; sub(/.*,/, "", t); if (t in lab) loop = 1 } \
	  END { check(); if (seen != 35) { print "$<: " seen " functions"; bad = 1 } exit bad }' $<
	@touch $@
all: $(addsuffix .ok,$(VOLREAD))
# Incomplete-type diagnostics: the default file must build, and each
# -DCASE=n must be turned away with the named diagnostic.
all: parserdiag.ok
parserdiag.ok: parserdiag.c
	@zcc +test -vn -compiler=80cc -c $< -o parserdiag.o >/dev/null 2>&1 || { echo "parserdiag default does not compile"; exit 1; }
	@for t in "1:of incomplete type" "2:never completed" "3:lvalue of incomplete type" "4:sizeof of incomplete type" "5:sizeof of incomplete type"; do \
	  n=$${t%%:*}; msg=$${t##*:}; \
	  out=$$(zcc +test -vn -compiler=80cc -DCASE=$$n -c $< -o parserdiag.o 2>&1) && { echo "parserdiag CASE $$n compiles but must not"; exit 1; }; \
	  echo "$$out" | grep -q "$$msg" || { echo "parserdiag CASE $$n missing diagnostic '$$msg': $$out"; exit 1; }; \
	done
	@rm -f parserdiag.o
	@touch $@

# A second storage class after a same-line trailing class, and a
# same-line block extern with an initialiser, are errors.
all: storlate_bad.ok
storlate_bad.ok: storlate_bad.c
	@for n in 0 1 2 3 4 5; do \
	  out=$$(zcc +test -vn -compiler=80cc -DCASE=$$n -c $< -o storlate_bad.o 2>&1) && { echo "storlate_bad CASE $$n compiles but must not"; exit 1; }; \
	  echo "$$out" | grep -q -e "more than one storage class" -e "block-scope extern" || { echo "storlate_bad CASE $$n missing diagnostic: $$out"; exit 1; }; \
	done
	@rm -f storlate_bad.o
	@touch $@

# A direct identifier past the symbol field is an error. Two names that
# share a 126-character prefix must not become one symbol, in one file
# or across two.
all: symbound_bad.ok
symbound_bad.ok: symbound_bad.c symbound_tua.c symbound_tub.c
	@for n in 0 1 2 3; do \
	  rm -f symbound_bad.o; \
	  out=$$(zcc +test -vn -compiler=80cc -DCASE=$$n -c symbound_bad.c -o symbound_bad.o 2>&1) && { echo "symbound_bad CASE $$n compiles but must not"; exit 1; }; \
	  echo "$$out" | grep -q "a symbol name is too long" || { echo "symbound_bad CASE $$n missing diagnostic: $$out"; exit 1; }; \
	  if echo "$$out" | grep -q "buffer overflow"; then echo "symbound_bad CASE $$n overflowed: $$out"; exit 1; fi; \
	done
	@rm -f symbound_bad.o; \
	  out=$$(zcc +test -vn -compiler=80cc -clib=gbz80 -DCASE=0 -c symbound_bad.c -o symbound_bad.o 2>&1) && { echo "symbound_bad gbz80 compiles but must not"; exit 1; }; \
	  echo "$$out" | grep -q "a symbol name is too long" || { echo "symbound_bad gbz80 missing diagnostic: $$out"; exit 1; }
	@rm -f symbound_tu.bin symbound_tua.o symbound_tub.o; \
	  out=$$(zcc +test -vn -compiler=80cc symbound_tua.c symbound_tub.c -o symbound_tu.bin -m 2>&1) && { echo "symbound two-TU linked"; exit 1; }; \
	  echo "$$out" | grep -q "a symbol name is too long" || { echo "symbound two-TU missing diagnostic: $$out"; exit 1; }
	@rm -f symbound_bad.o symbound_tu.bin symbound_tua.o symbound_tub.o symbound_tu.map
	@touch $@

# A storage class is not a declarator name inside a cast or sizeof.
all: caststor_bad.ok
caststor_bad.ok: caststor_bad.c
	@for n in 0 1 2 3 4 5 6 7 8 9 10 11; do \
	  rm -f caststor_bad.o; \
	  out=$$(zcc +test -vn -compiler=80cc -DCASE=$$n -c caststor_bad.c -o caststor_bad.o 2>&1) && { echo "caststor_bad CASE $$n compiles but must not"; exit 1; }; \
	  echo "$$out" | grep -q "a storage class is not permitted in a type name" || { echo "caststor_bad CASE $$n missing diagnostic: $$out"; exit 1; }; \
	done
	@rm -f caststor_bad.o
	@touch $@

# A storage class is not a parameter name in a declaration.
all: parmstor_bad.ok
parmstor_bad.ok: parmstor_bad.c
	@for n in 0 1 2 3 4 5 6 7 8 9; do \
	  rm -f parmstor_bad.o; \
	  out=$$(zcc +test -vn -compiler=80cc -DCASE=$$n -c parmstor_bad.c -o parmstor_bad.o 2>&1) && { echo "parmstor_bad CASE $$n compiles but must not"; exit 1; }; \
	  echo "$$out" | grep -q "a storage class is not permitted in a type name" || { echo "parmstor_bad CASE $$n missing diagnostic: $$out"; exit 1; }; \
	done
	@rm -f parmstor_bad.o
	@touch $@

# A direct identifier that spells a reserved derived key is not that static.
all: derivedkey_bad.ok
derivedkey_bad.ok: derivedkey_bad.c
	@out=$$(zcc +test -vn -compiler=80cc -c $< -o derivedkey_bad.o 2>&1) && { echo "derivedkey_bad compiles but must not"; exit 1; }; \
	echo "$$out" | grep -q "a symbol name collides with a derived name" || { echo "derivedkey_bad missing diagnostic: $$out"; exit 1; }
	@rm -f derivedkey_bad.o
	@touch $@

all: desigubits.ok
desigubits.ok: desigubits.c
	@out=$$(zcc +test -vn -compiler=80cc -c $< -o desigubits.o 2>&1) && { echo "desigubits compiles but must not"; exit 1; }; \
	echo "$$out" | grep -q "Overlapping bitfield designators are not supported" || { echo "desigubits missing diagnostic: $$out"; exit 1; }
	@rm -f desigubits.o
	@touch $@

$(call longir,ifdecl,std fp 8080 gbz80 ez80 r4k,-lm)
$(call longir,braceinit,std fp 8080 gbz80 ez80 r4k,-lm)
$(call longir,namedloop,std fp 8080 gbz80 ez80 r4k,-lm)
$(call longir,sizeof_expr,std fp 8080 gbz80 ez80 r4k,-lm)
$(call longir,c23defs,std fp 8080 gbz80 ez80 r4k,-lm)
$(call longir,complit_static,std fp 8080 gbz80 ez80 r4k,-lm)
$(call longir,stdbit,std fp 8080 gbz80 ez80 r4k,-lm)
# the 64-bit forms are for the Z80 family; the others keep a 64-bit value in memory
$(call longir,stdbit_ull,std fp ez80 r4k,-lm)

$(call longir,ucn,std fp 8080 gbz80 ez80 r4k,-lm)
$(call longir,u8cast,std fp 8080 gbz80 ez80 r4k,-lm)
$(call longir,strinit,std fp 8080 gbz80 ez80 r4k,-lm)
$(call longir,strptr,std fp 8080 gbz80 ez80 r4k,-lm)
$(call longir,dehome_shift,std fp 8080 gbz80 ez80 r4k,-lm)

$(call longir,copyprop_global,std fp 8080 gbz80 ez80 r4k,-lm)
$(call longir,copyprop_global_off,std,-Cc--opt-disable=copy-prop-global -lm,copyprop_global.c)

# a copy of an unwritten parameter, read in two blocks, keeps no frame slot; copy-prop-global is what removes it
all: copyprop_global_asm.ok
copyprop_global_asm.asm: copyprop_global.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
copyprop_global_asm.ok: copyprop_global_asm.asm
	@n=$$(awk '$$0 == "._across_blocks" {p=1; next} p && /^\._/ {exit} p' $< | grep -cE '^[[:space:]]+(dec|inc)[[:space:]]+sp' || true); \
	  test $$n -eq 0 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: across_blocks keeps a frame slot ($$n sp adjusts) $(RESET)" ; exit 1; }
	@touch $@

$(call longir,noreturn,std fp 8080 gbz80 r2ka z180,-lm)

# a [[noreturn]] callee drops the clean-up and epilogue after the call
all:	noreturn_asm.bin
noreturn_asm.bin: noreturn_asm.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -S noreturn_asm.c -o noreturn_on.asm
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=noreturn -S noreturn_asm.c -o noreturn_off.asm
	@on=`wc -l < noreturn_on.asm`; off=`wc -l < noreturn_off.asm`; if [ $$on -ge $$off ]; then echo "$(RED)" `date +%H:%M:%S` " Test failure: noreturn did not shrink the code ($$on vs $$off lines) $(RESET)" ; exit 1; fi
	@rm -f noreturn_on.asm noreturn_off.asm

# nodiscard / deprecated warnings: six deprecated uses and two dropped results
all:	attr_diag.bin
attr_diag.bin: attr_diag.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -S attr_diag.c -o attr_diag.asm 2> attr_diag.log; \
	d=`grep -c 'Wdeprecated-declarations' attr_diag.log`; n=`grep -c 'Wunused-result' attr_diag.log`; \
	rm -f attr_diag.asm attr_diag.log; \
	if [ "$$d" != 6 ] || [ "$$n" != 2 ]; then echo "$(RED)" `date +%H:%M:%S` " Test failure: attribute diagnostics ($$d deprecated, $$n nodiscard) $(RESET)" ; exit 1; fi

# a universal character name that is not valid, or a character that does not fit a character constant, says why.
# One file each: a lexical error is fatal, so a file reports only its first.
all:	ucn_diag.bin
ucn_diag.bin: ucn_diag_a.c ucn_diag_b.c ucn_diag_c.c ucn_diag_d.c ucn_diag_e.c
	@for t in "a:does not fit a character constant" "b:is not a valid universal character name" \
	          "c:incomplete universal character name" "d:is not a valid universal character name" \
	          "e:a character constant holds one byte"; do \
	  f=ucn_diag_$${t%%:*}.c; want="$${t#*:}"; \
	  zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -S $$f -o ucn_diag.asm 2> ucn_diag.log; \
	  n=`grep -c "$$want" ucn_diag.log`; \
	  rm -f ucn_diag.asm ucn_diag.log; \
	  if [ "$$n" = 0 ]; then echo "$(RED)" `date +%H:%M:%S` " Test failure: $$f does not report '$$want' $(RESET)" ; exit 1; fi; \
	done

# an out-of-range octal escape is reported
all:	strlit_diag.bin
strlit_diag.bin: strlit_diag_d.c
	@for t in "d:Octal escape sequence out of range"; do \
	  f=strlit_diag_$${t%%:*}.c; want="$${t#*:}"; \
	  zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -S $$f -o strlit_diag.asm 2> strlit_diag.log; \
	  n=`grep -c "$$want" strlit_diag.log`; \
	  rm -f strlit_diag.asm strlit_diag.log; \
	  if [ "$$n" = 0 ]; then echo "$(RED)" `date +%H:%M:%S` " Test failure: $$f does not report '$$want' $(RESET)" ; exit 1; fi; \
	done

# a struct is initialised only from its own type, and an array of non-characters never from a string (N3346)
all:	initconstraint_diag.bin
initconstraint_diag.bin: initconstraint_diag_a.c initconstraint_diag_b.c initconstraint_diag_c.c initconstraint_ok.c
	@for t in "a:Initialising 'struct point' from an expression of incompatible type 'struct other'" "b:non-character elements" "c:Assigning to 'struct point' from an expression of incompatible type 'struct other'"; do \
	  f=initconstraint_diag_$${t%%:*}.c; want="$${t#*:}"; \
	  zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -S $$f -o initconstraint_diag.asm 2> initconstraint_diag.log; \
	  n=`grep -c "$$want" initconstraint_diag.log`; \
	  rm -f initconstraint_diag.asm initconstraint_diag.log; \
	  if [ "$$n" = 0 ]; then echo "$(RED)" `date +%H:%M:%S` " Test failure: $$f does not report '$$want' $(RESET)" ; exit 1; fi; \
	done
	@zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -S initconstraint_ok.c -o initconstraint_ok.asm 2> initconstraint_ok.log || { echo "$(RED)" `date +%H:%M:%S` " Test failure: initconstraint_ok.c does not build $(RESET)" ; cat initconstraint_ok.log; rm -f initconstraint_ok.asm initconstraint_ok.log; exit 1; }; \
	rm -f initconstraint_ok.asm initconstraint_ok.log

# an object of an empty struct type is refused with a message that names the problem
all:	emptystruct_diag.bin
emptystruct_diag.bin: emptystruct_diag.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -S emptystruct_diag.c -o emptystruct_diag.asm 2> emptystruct_diag.log; \
	n=`grep -c 'empty struct type' emptystruct_diag.log`; \
	rm -f emptystruct_diag.asm emptystruct_diag.log; \
	if [ "$$n" != 1 ]; then echo "$(RED)" `date +%H:%M:%S` " Test failure: empty struct diagnostic ($$n messages) $(RESET)" ; exit 1; fi

# a tag redefined with different content is refused
all:	structinit_diag.bin
structinit_diag.bin: structinit_diag.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -S structinit_diag.c -o structinit_diag.asm 2> structinit_diag.log; \
	n=`grep -c 'with different content' structinit_diag.log`; \
	rm -f structinit_diag.asm structinit_diag.log; \
	if [ "$$n" != 1 ]; then echo "$(RED)" `date +%H:%M:%S` " Test failure: tag redefinition diagnostic ($$n messages) $(RESET)" ; exit 1; fi

# an argument passed to a function declared with () warns at the call
all:	emptyparam_call_diag.bin
emptyparam_call_diag.bin: emptyparam_call_diag.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -S emptyparam_call_diag.c -o emptyparam_call_diag.asm 2> emptyparam_call_diag.log; \
	n=`grep -c 'but is called with 1 argument' emptyparam_call_diag.log`; \
	rm -f emptyparam_call_diag.asm emptyparam_call_diag.log; \
	if [ "$$n" != 1 ]; then echo "$(RED)" `date +%H:%M:%S` " Test failure: empty parameter list call diagnostic ($$n messages) $(RESET)" ; exit 1; fi

# a noreturn function that can return warns
all:	noreturn_diag.bin
noreturn_diag.bin: noreturn_diag.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -S noreturn_diag.c -o noreturn_diag.asm 2> noreturn_diag.log; \
	n=`grep -c 'Winvalid-noreturn' noreturn_diag.log`; \
	rm -f noreturn_diag.asm noreturn_diag.log; \
	if [ "$$n" != 4 ]; then echo "$(RED)" `date +%H:%M:%S` " Test failure: noreturn diagnostics ($$n warnings) $(RESET)" ; exit 1; fi

# a source file that preprocesses to nothing compiles
all:	empty_tu.bin
empty_tu.bin: empty_tu.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -S empty_tu.c -o empty_tu.asm
	@rm -f empty_tu.asm

# main falls off its closing brace: it returns 0 (C99 5.1.2.2.3); a void main is left alone
mainret_80cc.asm: mainret.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@
mainret_void_80cc.asm: mainret_void.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o $@
mainret_80cc.ok: mainret_80cc.asm
	@test $$(awk '/^\._main$$/{p=1;next} /^\._/{p=0} p' $< | tr -d '\r' | grep -cE '^[[:space:]]ld[[:space:]]+hl,0') -ge 1 || { echo "main does not load 0 before returning ($<)"; exit 1; }
	@touch $@
mainret_void_80cc.ok: mainret_void_80cc.asm
	@test $$(awk '/^\._main$$/{p=1;next} /^\._/{p=0} p' $< | tr -d '\r' | grep -cE '^[[:space:]]ld[[:space:]]+hl,0') -eq 0 || { echo "a void main loads a return value ($<)"; exit 1; }
	@touch $@
all: mainret_80cc.ok mainret_void_80cc.ok

# N3344: the void of an empty parameter list takes no qualifier, storage class or `...`. The file builds as it
# is, and each -DCASE=n is rejected.
voidparam.ok: voidparam.c
	zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o voidparam_ok.asm
	@for n in 1 2 3; do \
	  if zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -DCASE=$$n -S $< -o voidparam_$$n.asm > /dev/null 2>&1; then \
	    echo "$(RED)" `date +%H:%M:%S` " Test failure: voidparam.c -DCASE=$$n was accepted $(RESET)"; exit 1; fi; done
	@rm -f voidparam_*.asm
	@touch $@
all: voidparam.ok

# N3410: one identifier cannot have both internal and external linkage in a file. The file builds without a
# warning as it is, and each -DCASE=n gives a linkage-conflict warning.
linkageconflict.ok: linkageconflict.c
	@zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o linkageconflict_ok.asm 2> linkageconflict_ok.log; \
	  if grep -q linkage-conflict linkageconflict_ok.log; then echo "$(RED)" `date +%H:%M:%S` " Test failure: linkageconflict.c warns as it is $(RESET)"; exit 1; fi
	@for n in 1 2; do \
	  zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -DCASE=$$n -S $< -o linkageconflict_$$n.asm 2> linkageconflict_$$n.log; \
	  if ! grep -q linkage-conflict linkageconflict_$$n.log; then echo "$(RED)" `date +%H:%M:%S` " Test failure: linkageconflict.c -DCASE=$$n gave no warning $(RESET)"; exit 1; fi; done
	@rm -f linkageconflict_*.asm linkageconflict_*.log
	@touch $@
all: linkageconflict.ok

# N2432: an identifier-list definition warns, once, and only that one; the warning can be turned off
krdef.ok: krdef.c
	@zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $< -o krdef.asm 2> krdef.log; \
	  test $$(grep -c 'Wkr-definition' krdef.log) -eq 1 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: krdef.c does not warn exactly once $(RESET)"; exit 1; }
	@zcc +test -vn -compiler=80cc -Cc-Wno-kr-definition -I$(FRAMEWORK_DIR) -S $< -o krdef.asm 2> krdef.log; \
	  test $$(grep -c 'Wkr-definition' krdef.log) -eq 0 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: -Wno-kr-definition still warns $(RESET)"; exit 1; }
	@zcc +test -vn -compiler=80cc -Cc--no-c23 -I$(FRAMEWORK_DIR) -S $< -o krdef.asm 2> krdef.log; \
	  test $$(grep -c 'Wkr-definition' krdef.log) -eq 0 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: --no-c23 still warns $(RESET)"; exit 1; }
	@rm -f krdef.asm krdef.log
	@touch $@
all: krdef.ok

$(call longir,truefalse,std fp 8080 gbz80 r4k ez80,-lm)
$(call longir,u8type,std fp 8080 gbz80 r4k ez80,-lm)
$(call longir,enumfixed,std fp 8080 gbz80 r4k ez80,-lm)
$(call longir,longinit,std fp 8080 8085 gbz80 vm1 r4k z180 ez80 z80n r2ka kc160,-lm)
$(call longir,selfinit,std fp 8080 8085 gbz80 vm1 r4k z180 ez80 z80n r2ka kc160,-lm)

# C2y constraints: each file builds as it is, and its -DCASE=1 is rejected
c2yconstraints.ok: blockstatic.c incompletelvalue.c
	@for f in blockstatic incompletelvalue; do \
	  zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -S $$f.c -o $$f.asm > /dev/null 2>&1 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: $$f.c does not build $(RESET)"; exit 1; }; \
	  if zcc +test -vn -compiler=80cc -I$(FRAMEWORK_DIR) -DCASE=1 -S $$f.c -o $$f.asm > /dev/null 2>&1; then \
	    echo "$(RED)" `date +%H:%M:%S` " Test failure: $$f.c -DCASE=1 was accepted $(RESET)"; exit 1; fi; done
	@rm -f blockstatic.asm incompletelvalue.asm
	@touch $@
all: c2yconstraints.ok

# -std=: __STDC_VERSION__, the C23 features, <stdbool.h>, and sccz80 staying at C99
stdopt.ok: stdver.c stdc23.c stdbool_use.c
	@chk() { want=$$1; shift; got=`zcc +test -vn "$$@" -E stdver.c -o stdver.i 2>/dev/null; grep -E '^long version' stdver.i | tr -d ' ;' | sed 's/.*=//'`; \
	  if [ "$$got" != "$$want" ]; then echo "$(RED)" `date +%H:%M:%S` " Test failure: $$* gives __STDC_VERSION__ $$got, wanted $$want $(RESET)"; exit 1; fi; }; \
	chk 202311L -compiler=80cc; chk 201112L -compiler=80cc -std=c11; chk 201710L -compiler=80cc -std=gnu17; \
	chk 202311L -compiler=80cc -std=c23; chk 202400L -compiler=80cc -std=c2y; \
	chk 199901L -compiler=sccz80; chk 199901L -compiler=sccz80 -std=c23; \
	chk 199901L -compiler=sdcc; chk 201112L -compiler=sdcc -std=c11; chk 202400L -compiler=sdcc -std=c2y
	@zcc +test -vn -compiler=80cc -std=c23 -S stdc23.c -o stdc23.asm > /dev/null 2>&1 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: -std=c23 rejects C23 code $(RESET)"; exit 1; }
	@for s in c11 c17 gnu99; do \
	  if zcc +test -vn -compiler=80cc -std=$$s -S stdc23.c -o stdc23.asm > /dev/null 2>&1; then \
	    echo "$(RED)" `date +%H:%M:%S` " Test failure: -std=$$s accepts C23 code $(RESET)"; exit 1; fi; done
	@if zcc +test -vn -compiler=80cc -std=c77 -E stdver.c -o stdver.i > /dev/null 2>&1; then echo "$(RED)" `date +%H:%M:%S` " Test failure: an unknown -std= was accepted $(RESET)"; exit 1; fi
	@for c in "-compiler=80cc" "-compiler=80cc -std=c11" "-compiler=80cc -std=c23" "-compiler=sccz80" "-compiler=sdcc" "-compiler=sdcc -std=c11" "-compiler=sdcc -std=c2y"; do \
	  zcc +test -vn $$c -S stdbool_use.c -o stdbool_use.asm > /dev/null 2>&1 || { echo "$(RED)" `date +%H:%M:%S` " Test failure: stdbool.h does not build with $$c $(RESET)"; exit 1; }; done
	@rm -f stdver.i stdc23.asm stdbool_use.asm
	@touch $@
all: stdopt.ok

# Compiling the same file twice must give the same asm. Two bugs broke this in -fframe-pointer
# builds: render_loop_weights read uninitialised memory, and the DE vetoes were keyed on a Func
# address that the next function reused. Both show as run-to-run variation, so build it repeatedly.
all: determ_fp.ok
determ_fp.ok: ptrloop.c
	@rm -f $@.*.asm; \
	for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do \
	  zcc +test -vn -compiler=80cc -Cc-fframe-pointer -I$(FRAMEWORK_DIR) -S $< -o $@.$$i.asm && grep -v 'Module compile time' $@.$$i.asm > $@.$$i.cmp; \
	done; \
	for i in 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20; do \
	  cmp -s $@.1.cmp $@.$$i.cmp || { echo "$(RED)" `date +%H:%M:%S` " Test failure: $< compiled differently on run $$i $(RESET)" ; exit 1; }; \
	done; rm -f $@.*.asm $@.*.cmp; touch $@

# `(*X)++` kept an Op* across emits that can move the op array (z80-bench puff segfaulted on Linux).
# The stale read only crashes where freed memory is unmapped, so this pins the codegen, not the crash.
$(call longir,stepderef,std fp 8080 gbz80,-lm)
$(call longir,dehlloop,std fp 8080 8085 vm1 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp,-lm)
dehlloop_asm.asm: dehlloop.c
	zcc +test -vn -compiler=80cc -Cc-fframe-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
dehlloop_asm.ok: dehlloop_asm.asm
	@awk '/^\._crc32_loop/{p=1;next} p&&/^; Function/{exit} p' $< | grep -qE '^[[:space:]]rl[[:space:]]+e$$' || { echo "no rl e in crc32_loop"; exit 1; }
	@awk '/^\._crc32_loop/{p=1;next} p&&/^; Function/{exit} p' $< | grep -qE '^[[:space:]]pop[[:space:]]+(hl|de)' && { echo "crc32_loop still pops the long inside"; exit 1; } || true
	@awk '/^\._msb_first/{p=1;next} p&&/^; Function/{exit} p' $< | grep -qE '^[[:space:]]rl[[:space:]]+e$$' || { echo "no rl e in msb_first"; exit 1; }
	@awk '/^\._refl_arms/{p=1;next} p&&/^; Function/{exit} p' $< | grep -qE '^[[:space:]]rr[[:space:]]+e$$' || { echo "no rr e in refl_arms"; exit 1; }
	@touch $@
all: dehlloop_asm.ok
dehlloop_off.bin: $(SOURCES) dehlloop.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=dehl-region -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: dehlloop_off.bin
$(call longir,shlcxor,std fp 8080 8085 gbz80 r4k ez80 z80n z180 r2ka kc160 kc160_fp r2ka_fp r6k r800,-lm)
shlcxor_asm.asm: shlcxor.c
	zcc +test -vn -compiler=80cc -Cc-fframe-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
shlcxor_asm.ok: shlcxor_asm.asm
	@for f in l8 r8 l16 r16 l32 r32 xt8; do awk -v f="^\\._$$f$$" '$$0 ~ f {p=1;next} p&&/^; Function/{exit} p' $< | grep -qE 'jr[[:space:]]+nc,' || { echo "no carry branch in $$f"; exit 1; }; done
	@touch $@
all: shlcxor_asm.ok
shlcxor_off.bin: $(SOURCES) shlcxor.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=shl-cxor -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: shlcxor_off.bin
$(call longir,boolbranch,std fp 8080 8085 gbz80 r4k z180 ez80 z80n)
$(call longir,boolbranch,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,callrestore_bc,std fp 8080 8085 gbz80 r4k z180 ez80 z80n,-lm)
$(call longir,callrestore_bc,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
$(call longir,crcbits_ecnt,std fp 8080 8085 gbz80 r4k z180 ez80 z80n r800,-lm)
$(call longir,crcbits_ecnt,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp)
crcbits_ecnt_%.asm: crcbits_ecnt.c
	zcc +test -vn -compiler=80cc -clib=$* -Cc--opt-disable=bc-hl-djnz -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
crcbits_ecnt_%.ok: crcbits_ecnt_%.asm
	@awk '/^\._crc16$$/ {p=1;next} p&&/^; Function/{exit} p' $< | grep -qE 'dec[[:space:]]+e$$' || { echo "no dec e in crc16 ($*)"; exit 1; }
	@touch $@
all: crcbits_ecnt_kc160.ok crcbits_ecnt_rabbit.ok crcbits_ecnt_rabbit4k.ok
crcbits_bcnt_%.asm: crcbits_ecnt.c
	zcc +test -vn -compiler=80cc -clib=$* -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
crcbits_bcnt_%.ok: crcbits_bcnt_%.asm
	@awk '/^\._crc16$$/ {p=1;next} p&&/^; Function/{exit} p' $< | grep -qE '(djnz|dec[[:space:]]+b$$)' || { echo "no B counter in crc16 ($*)"; exit 1; }
	@touch $@
all: crcbits_bcnt_kc160.ok crcbits_bcnt_rabbit.ok crcbits_bcnt_rabbit4k.ok
$(call longir,bchlregion,std fp 8080 8085 gbz80 r4k z180 ez80 z80n r800,-lm)
$(call longir,bchlregion,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp z180_fp ez80_fp z80n_fp)
bchlregion_asm_%.asm: bchlregion.c
	zcc +test -vn -compiler=80cc -clib=$* -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
bchlregion_asm_%.ok: bchlregion_asm_%.asm
	@for f in crc_left crc_right crc_two; do awk -v f="^\\._$$f$$" '$$0 ~ f {p=1;next} p&&/^; Function/{exit} p' $< | grep -qE 'ld[[:space:]]+hl,bc' || { echo "no BC->HL copy in $$f ($*)"; exit 1; }; done
	@touch $@
all: bchlregion_asm_kc160.ok bchlregion_asm_rabbit.ok bchlregion_asm_z180.ok
bchlregion_off.bin: $(SOURCES) bchlregion.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=bc-hl-region -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: bchlregion_off.bin
bchlregion_asm_gbz80.asm: bchlregion.c
	zcc +test -vn -compiler=80cc -clib=gbz80 -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
bchlregion_asm_gbz80.ok: bchlregion_asm_gbz80.asm
	@for f in crc_left crc_right; do awk -v f="^\\._$$f$$" '$$0 ~ f {p=1;next} p&&/^; Function/{exit} p' $< | grep -qE '(add[[:space:]]+hl,hl|srl[[:space:]]+h)' || { echo "no HL shift in $$f (gbz80)"; exit 1; }; done
	@touch $@
all: bchlregion_asm_gbz80.ok
bchlregion_djnz.asm: bchlregion.c
	zcc +test -vn -compiler=80cc -Cc-fframe-pointer -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
bchlregion_djnz.ok: bchlregion_djnz.asm
	@for f in crc_left crc_right; do awk -v f="^\\._$$f$$" '$$0 ~ f {p=1;next} p&&/^; Function/{exit} p' $< | grep -qE 'djnz' || { echo "no djnz in $$f"; exit 1; }; done
	@touch $@
all: bchlregion_djnz.ok
bchlregion_nodjnz.bin: $(SOURCES) bchlregion.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=bc-hl-djnz -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: bchlregion_nodjnz.bin
dehlloop_asm_gbz80.asm: dehlloop.c
	zcc +test -vn -compiler=80cc -clib=gbz80 -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
dehlloop_asm_gbz80.ok: dehlloop_asm_gbz80.asm
	@for f in crc32_loop msb_first; do awk -v f="^\\\\._$$f$$" '$$0 ~ f {p=1;next} p&&/^; Function/{exit} p' $< | grep -qE '^[[:space:]]dec[[:space:]]+b$$' || { echo "no dec b in $$f (gbz80)"; exit 1; }; done
	@touch $@
all: dehlloop_asm_gbz80.ok
dehlloop_nocnt.bin: $(SOURCES) dehlloop.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=dehl-cnt-b -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: dehlloop_nocnt.bin
dehlloop_asm_8085.asm: dehlloop.c
	zcc +test -vn -compiler=80cc -clib=8085 -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
dehlloop_asm_8085.ok: dehlloop_asm_8085.asm
	@for f in crc32_loop msb_first; do awk -v f="^\\._$$f$$" '$$0 ~ f {p=1;next} p&&/^; Function/{exit} p' $< | grep -qE '^[[:space:]]rl[[:space:]]+de$$' || { echo "no rl de in $$f (8085)"; exit 1; }; done
	@touch $@
all: dehlloop_asm_8085.ok
$(call longir,poststepfuse,std fp 8080 8085 vm1 gbz80 r4k z180 ez80 z80n r800,-lm)
$(call longir,poststepfuse,r2ka kc160 r6k r2ka_fp kc160_fp r6k_fp z180_fp ez80_fp z80n_fp)
poststepfuse_asm_%.asm: poststepfuse.c
	zcc +test -vn -compiler=80cc -clib=$* -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
poststepfuse_asm_%.ok: poststepfuse_asm_%.asm
	@for f in slot_loop body_reads two_loops; do awk -v f="^\\\\._$$f$$" '$$0 ~ f {p=1;next} p&&/^; Function/{exit} p' $< | tr '\n\t' '; ' | grep -qE '_pd_|or l; dec hl; push hl' || { echo "no fused step in $$f ($*)"; exit 1; }; done
	@! awk '/^\._live_after$$/ {p=1;next} p&&/^; Function/{exit} p' $< | tr '\n\t' '; ' | grep -qE '_pd_|or l; dec hl; push hl' || { echo "live_after fused ($*)"; exit 1; }
	@touch $@
all: poststepfuse_asm_gbz80.ok poststepfuse_asm_rabbit.ok poststepfuse_asm_z180.ok poststepfuse_asm_8085.ok
poststepfuse_off.bin: $(SOURCES) poststepfuse.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc--opt-disable=poststep-test -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: poststepfuse_off.bin
poststepfuse_ix.bin: $(SOURCES) poststepfuse.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fframe-pointer -Cc--opt-disable=sp-flip-ticks -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: poststepfuse_ix.bin
poststepfuse_ix.asm: poststepfuse.c
	zcc +test -vn -compiler=80cc -Cc-fframe-pointer -Cc--opt-disable=sp-flip-ticks -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
poststepfuse_ix.ok: poststepfuse_ix.asm
	@awk '/^\._slot_loop$$/ {p=1;next} p&&/^; Function/{exit} p' $< | grep -qE 'dec[[:space:]]+\(ix' || { echo "no (ix+d) fused step in slot_loop"; exit 1; }
	@touch $@
all: poststepfuse_ix.ok
dehlloop_bsp.bin: $(SOURCES) dehlloop.c
	zcc +test -vn $(if $(COMPILER),-compiler=$(COMPILER)) -Cc-fomit-frame-pointer -Cc--opt-disable=cd-counter-idxhalf -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$(FRAMEWORK_DIR) $^ -o $@ -m
	@$(MACHINE)  $@ || { echo "$(RED)" `date +%H:%M:%S` " Test failure $(RESET)" ; exit 1; }
all: dehlloop_bsp.bin
dehlloop_bsp.asm: dehlloop.c
	zcc +test -vn -compiler=80cc -Cc-fomit-frame-pointer -Cc--opt-disable=cd-counter-idxhalf -I$(FRAMEWORK_DIR) -S $< -o $@ $(ASM_LF)
dehlloop_bsp.ok: dehlloop_bsp.asm
	@for f in crc32_loop msb_first; do awk -v f="^\\\\._$$f$$" '$$0 ~ f {p=1;next} p&&/^; Function/{exit} p' $< | grep -q 'djnz' || { echo "no djnz in $$f (sp mode, B counter)"; exit 1; }; done
	@touch $@
all: dehlloop_bsp.ok

# Every gate this work added, switched off: the tests still pass, on a CPU of each kind. A line is
# "test:gate"; GATEOFF_CPUS are "name:zcc flags:ticks flag".
GATEOFF_PAIRS = shlcxor:shl-cxor shlcxor:shl-cxor-inplace shlcxor:shl-cxor-bc \
    shlcxor:shl-cxor-tos shlcxor:bool-mul shlcxor:inline-opt-cost shlcxor:rdel-shift \
    bchlregion:shl-cxor-inplace bchlregion:shl-cxor-bc bchlregion:ehome-exit-dead \
    bchlregion:gbz80-countdown bchlregion:bc-hl-djnz crcbits_ecnt:ehome-exit-dead \
    crcbits_ecnt:gbz80-countdown crcbits_ecnt:shl-cxor-inplace dehlloop:dehl-region-808x \
    dehlloop:rdel-shift dehlloop:gbz80-countdown dehlloop:dehl-cnt-b dehlloop:shl-cxor-bc \
    poststepfuse:poststep-test poststepfuse:poststep-test-tos
GATEOFF_CPUS = z80::  gbz80:-clib=gbz80:-mgbz80 i8085:-clib=8085:-m8085 kc160:-clib=kc160:-mkc160

define gateoff_rule
$(1)_off_$(2)_$(3).bin: $$(SOURCES) $(1).c
	zcc +test -vn $$(if $$(COMPILER),-compiler=$$(COMPILER)) $(4) -Cc--opt-disable=$(2) -DNO_LOG_RUNNING -DNO_LOG_PASSED -I$$(FRAMEWORK_DIR) $$^ -o $$@ -m
	@$$(MACHINE) $(5) $$@ || { echo "$$(RED)" `date +%H:%M:%S` " Test failure $$(RESET)" ; exit 1; }
all: $(1)_off_$(2)_$(3).bin
endef
$(foreach p,$(GATEOFF_PAIRS),$(foreach c,$(GATEOFF_CPUS),\
  $(eval $(call gateoff_rule,$(word 1,$(subst :, ,$(p))),$(word 2,$(subst :, ,$(p))),$(word 1,$(subst :, ,$(c))),$(word 2,$(subst :, ,$(c))),$(word 3,$(subst :, ,$(c)))))))
