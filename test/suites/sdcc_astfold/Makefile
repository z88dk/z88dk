include ../make.config

# The bug is in the zsdcc front end, so build with zsdcc whatever the
# suite COMPILER is. Both -SO0 and -SO3 reach the rewrite.
all: astfold0.bin astfold3.bin

astfold0.bin: astfold.c
	zcc +test -vn -compiler=sdcc -SO0 $^ -o $@ -m
	$(MACHINE) -b msx $@ || { echo "$(RED)Test failure$(RESET)"; exit 1; }

astfold3.bin: astfold.c
	zcc +test -vn -compiler=sdcc -SO3 $^ -o $@ -m
	$(MACHINE) -b msx $@ || { echo "$(RED)Test failure$(RESET)"; exit 1; }

clean:
	rm -f astfold0.bin astfold3.bin *.map zcc_opt.def *~
