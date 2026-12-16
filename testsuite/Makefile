


SOURCES = $(wildcard *.c) $(wildcard z80n/*.c) $(wildcard rabbit/*.c) $(wildcard z180/*.c) $(wildcard 8080/*.c) $(wildcard 8085/*.c) $(wildcard vm1/*.c)
OUTPUT = $(SOURCES:.c=.opt)


all: $(OUTPUT)

8080/%.opt: 8080/%.c
	zcc +test -compiler=sccz80 -m8080 -vn -a $^ -o $@.tmp1
	@cat $@.tmp1 | grep -v '^;'  | grep -v MODULE|grep -v C_LINE > $@.tmp2
	diff -w $@.tmp2 results/$@
	@mv -f $@.tmp1 $@
	@rm $@.tmp2

8085/%.opt: 8085/%.c
	zcc +test -compiler=sccz80 -m8085 -vn -a $^ -o $@.tmp1
	@cat $@.tmp1 | grep -v '^;'  | grep -v MODULE|grep -v C_LINE > $@.tmp2
	diff -w $@.tmp2 results/$@
	@mv -f $@.tmp1 $@
	@rm $@.tmp2

vm1/%.opt: vm1/%.c
	zcc +test -compiler=sccz80 -mvm1 -vn -a $^ -o $@.tmp1
	@cat $@.tmp1 | grep -v '^;'  | grep -v MODULE|grep -v C_LINE > $@.tmp2
	diff -w $@.tmp2 results/$@
	@mv -f $@.tmp1 $@
	@rm $@.tmp2

z180/%.opt: z180/%.c
	zcc +test -compiler=sccz80 -mz180 -vn -a $^ -o $@.tmp1
	@cat $@.tmp1 | grep -v '^;'  | grep -v MODULE|grep -v C_LINE > $@.tmp2
	diff -w $@.tmp2 results/$@
	@mv -f $@.tmp1 $@
	@rm $@.tmp2

z80n/%.opt: z80n/%.c
	zcc +test -compiler=sccz80 -custom-copt-rules=../lib/arch/z80n/z80n_peephole -vn -a $^ -o $@.tmp1
	@cat $@.tmp1 | grep -v '^;'  | grep -v MODULE|grep -v C_LINE > $@.tmp2
	diff -w $@.tmp2 results/$@
	@mv -f $@.tmp1 $@
	@rm $@.tmp2

rabbit/%.opt: rabbit/%.c
	zcc +rcmx000 -compiler=sccz80 -vn -a $^ -o $@.tmp1
	@cat $@.tmp1 | grep -v '^;'  | grep -v MODULE|grep -v C_LINE > $@.tmp2
	diff -w $@.tmp2 results/$@
	@mv -f $@.tmp1 $@
	@rm $@.tmp2

mbf64_const.opt: mbf64_const.c
	zcc +test -compiler=sccz80 -fp-mode=mbf64 -vn -a $^ -o $@.tmp1
	@cat $@.tmp1 | grep -v '^;'  | grep -v MODULE|grep -v C_LINE > $@.tmp2
	diff -w $@.tmp2 results/$@
	@mv -f $@.tmp1 $@
	@rm $@.tmp2

%_ieee.opt:	%_ieee.c
	zcc +test -compiler=sccz80 -fp-mode=ieee -vn -a $^ -o $@.tmp1
	@cat $@.tmp1 | grep -v '^;'  | grep -v MODULE|grep -v C_LINE > $@.tmp2
	diff -w $@.tmp2 results/$@
	@mv -f $@.tmp1 $@
	@rm $@.tmp2


%.opt:	%.c
	zcc +test -compiler=sccz80 -vn -a $^ -o $@.tmp1
	@cat $@.tmp1 | grep -v '^;'  | grep -v MODULE|grep -v C_LINE > $@.tmp2
	diff -w $@.tmp2 results/$@
	@mv -f $@.tmp1 $@
	@rm $@.tmp2

clean:
	$(RM) -f $(OUTPUT)
