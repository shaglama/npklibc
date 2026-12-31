# Run by scripts/suite.sh in this checkout, using the sister binaries on PATH.
OUT := build/suite
CORE := build/O2/bytes.o build/O2/strings.o build/O2/ctype.o build/O2/io.o build/O2/net.o build/O2/core.o build/O2/language.o build/O2/numbers.o build/O2/util.o build/O2/finish.o build/O2/pthreads.o build/O2/math.o build/O2/real_input.o build/O2/trans.o build/O2/advanced.o

PIC := build/O2/pic/relocate.o $(patsubst build/O2/%.o,build/O2/pic/%.o,$(CORE))

$(OUT)/shout: $(OUT)/shout.o $(OUT)/crt1.o $(OUT)/libc.a
	npkld -static --gc-sections -o $@ $(OUT)/crt1.o $(OUT)/shout.o $(OUT)/libc.a

$(OUT)/shout.o: examples/shout.c $(wildcard include/*.h)
	npkcee -std=c17 -O2 -ffreestanding -fno-builtin -fno-stack-protector -nostdinc -Iinclude -c $< -o $@

$(OUT)/crt1.o: src/x86_64/crt1.asm
	npkasm -f elf64 $< -o $@

$(OUT)/floor.o: src/x86_64/floor.asm
	npkasm -f elf64 $< -o $@

$(OUT)/fenv.o: src/x86_64/fenv.asm
	npkasm -f elf64 $< -o $@

$(OUT)/thread_entry.o: src/x86_64/thread_entry.asm
	npkasm -f elf64 $< -o $@

$(OUT)/libc.a: $(CORE) $(OUT)/floor.o $(OUT)/fenv.o $(OUT)/thread_entry.o
	rm -f $@
	npkar rcsD $@ $^

$(OUT)/rcrt1.o: src/x86_64/crt1.asm
	npkasm -f elf64 -DSTATIC_PIE $< -o $@

$(OUT)/libc-pie.a: $(PIC) $(OUT)/floor.o $(OUT)/fenv.o $(OUT)/thread_entry.o
	rm -f $@
	npkar rcsD $@ $^
