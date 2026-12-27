# make -C tests/host            tests with the starter SoundFont
# make -C tests/host SF="a.sf2" also loads every preset of other banks
R := ../..
SF ?=
test: $(R)/card/offcut/STARTER.SF2
	@mkdir -p $(R)/build
	cc -g -O2 -std=gnu11 -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-sanitize=shift -I$(R)/common -I$(R)/arm9/source \
	   test.c $(R)/arm9/source/samples.c $(R)/arm9/source/engine.arm.c -lm -o $(R)/build/host_test
	$(R)/build/host_test $(R)/card/offcut/STARTER.SF2 $(SF)
