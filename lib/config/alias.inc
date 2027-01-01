

#
# Aliases used by the classic library
#
ALIAS   --conio-selector -pragma-redirect:fputc_cons=fputc_cons_selector 
ALIAS   --generic-console -pragma-redirect:fputc_cons=fputc_cons_generic -D__HAVE_GENCON -pragma-define:__HAVE_GENCON=1
ALIAS   --hardware-keyboard -pragma-redirect:fgetc_cons=fgetc_cons_inkey -pragma-redirect:getk=getk_inkey 
ALIAS   --vt100  -pragma-need=ansiterminal -D__CONIO_VT100 

#
# Math library aliases (classic)
#
ALIAS   --math-mbf32            -Cc-fp-mode=mbf32   -lmbf32@{ZCC_LIBCPU} -pragma-define:CLIB_32BIT_FLOATS=1 -Cc-D__MATH_MBF32 -Ca-D__MATH_MBF32 -D__MATH_MBF32
ALIAS   --math-mbf64            -Cc-fp-mode=mbf64   -pragma-define:CLIB_64BIT_FLOATS=1   -lmbf64
ALIAS   --math-bbc              -Cc-fp-mode=z88     -lbbc_math@{ZCC_LIBCPU}
ALIAS   --math-dai32            -Cc-fp-mode=am9511  -ldaimath32@{ZCC_LIBCPU} -pragma-define:CLIB_32BIT_FLOATS=1 -Cc-D__MATH_DAI32 -Ca-D__MATH_DAI32 -D__MATH_DAI32
ALIAS   --math-am9511           -Cc-fp-mode=ieee    -lam9511@{ZCC_LIBCPU} -pragma-define:CLIB_32BIT_FLOATS=1 -Cc-D__MATH_AM9511 -Ca-D__MATH_AM9511 -D__MATH_AM9511
ALIAS   --math-mc68882          -Cc-fp-mode=ieee    -lmc68882@{ZCC_LIBCPU} -pragma-define:CLIB_32BIT_FLOATS=1 -Cc-D__MATH_MC68882 -Ca-D__MATH_MC68882 -D__MATH_MC68882
ALIAS   --math-cpc              -Cc-fp-exponent-bias=128 -Cc-fp-mantissa-size=5     -lcpcz80_math -D__MATH_CPC
ALIAS   --fastmath              -lfastmath@{ZCC_LIBCPU}
ALIAS   --genmath               -Cc-fp-mode=z80 -lgenmath@{ZCC_LIBCPU} -Cc-D__MATH_GENMATH -Ca-D__MATH_GENMATH -D__MATH_GENMATH
ALIAS   --math48                -Cc-fp-mode=z80 -lmath48@{ZCC_LIBCPU} -Cc-D__MATH_MATH48 -Ca-D__MATH_MATH48 -D__MATH_MATH48
ALIAS   --mbf32                 -Cc-fp-mode=mbf32   -lmbf32@{ZCC_LIBCPU} -pragma-define:CLIB_32BIT_FLOATS=1 -Cc-D__MATH_MBF32 -Ca-D__MATH_MBF32 -D__MATH_MBF32
ALIAS   --mbf64                 -Cc-fp-mode=mbf64   -pragma-define:CLIB_64BIT_FLOATS=1   -lmbf64
ALIAS   --daimath               -Cc-fp-mode=am9511  -ldaimath32@{ZCC_LIBCPU} -pragma-define:CLIB_32BIT_FLOATS=1 -Cc-D__MATH_DAI32 -Ca-D__MATH_DAI32 -D__MATH_DAI32



#
# Math library aliases (classic + newlib)
#
ALIAS   --math16                                    -lmath16@{ZCC_LIBCPU} --opt-code-speed=inlineints -Cc-D__MATH_MATH16 -Ca-D__MATH_MATH16 -D__MATH_MATH16
ALIAS   --math32                -Cc-fp-mode=ieee    -lmath32@{ZCC_LIBCPU} -pragma-define:CLIB_32BIT_FLOATS=1 -Cc-D__MATH_MATH32 -Ca-D__MATH_MATH32 -D__MATH_MATH32
ALIAS   --am9511                -Cc-fp-mode=ieee    -lam9511@{ZCC_LIBCPU} -pragma-define:CLIB_32BIT_FLOATS=1 -Cc-D__MATH_AM9511 -Ca-D__MATH_AM9511 -D__MATH_AM9511
ALIAS   --am9511h               -Cc-fp-mode=ieee    -lam9511h@{ZCC_LIBCPU} -pragma-define:CLIB_32BIT_FLOATS=1 -Cc-D__MATH_AM9511 -Ca-D__MATH_AM9511 -D__MATH_AM9511

