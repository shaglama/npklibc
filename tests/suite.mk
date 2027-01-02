# Run by scripts/suite.sh in this checkout, using the sister binaries on PATH.
OUT := build/suite
CORE := build/O2/bytes.o build/O2/strings.o build/O2/ctype.o build/O2/io.o build/O2/net.o build/O2/core.o build/O2/language.o build/O2/numbers.o build/O2/util.o build/O2/finish.o build/O2/pthreads.o build/O2/math.o build/O2/real_input.o build/O2/trans.o build/O2/advanced.o

SHARED := $(patsubst build/O2/%.o,build/O2/pic/%.o,$(CORE))
PIC := build/O2/pic/relocate.o $(SHARED)

$(OUT)/shout: $(OUT)/shout.o $(OUT)/crt1.o $(OUT)/libc.a
	npkld -static --gc-sections -o $@ $(OUT)/crt1.o $(OUT)/shout.o $(OUT)/libc.a

$(OUT)/shout.o: examples/shout.c $(wildcard include/*.h)
	npkcee -std=c17 -O2 -ffreestanding -fno-builtin -fno-stack-protector -nostdinc -Iinclude -c $< -o $@

# The static objects keep the library's names apart from the program's.
NAMES := python3 scripts/archive_names.py

$(OUT)/crt1.o: src/x86_64/crt1.asm
	mkdir -p $(OUT)/startup
	npkasm -f elf64 $< -o $(OUT)/startup/crt1.o
	$(NAMES) $(OUT) $(OUT)/startup/crt1.o

$(OUT)/floor.o: src/x86_64/floor.asm
	npkasm -f elf64 $< -o $@

$(OUT)/fenv.o: src/x86_64/fenv.asm
	npkasm -f elf64 $< -o $@

$(OUT)/thread_entry.o: src/x86_64/thread_entry.asm
	npkasm -f elf64 $< -o $@

$(OUT)/libc.a: $(CORE) $(OUT)/floor.o $(OUT)/fenv.o $(OUT)/thread_entry.o
	rm -f $@
	$(NAMES) $(OUT)/static $^
	npkar rcsD $@ $(addprefix $(OUT)/static/,$(notdir $^))

$(OUT)/rcrt1.o: src/x86_64/crt1.asm
	mkdir -p $(OUT)/startup
	npkasm -f elf64 -DSTATIC_PIE $< -o $(OUT)/startup/rcrt1.o
	$(NAMES) $(OUT) $(OUT)/startup/rcrt1.o

$(OUT)/libc-pie.a: $(PIC) $(OUT)/floor.o $(OUT)/fenv.o $(OUT)/thread_entry.o
	rm -f $@
	$(NAMES) $(OUT)/static/pic $^
	npkar rcsD $@ $(addprefix $(OUT)/static/pic/,$(notdir $^))

$(OUT)/dcrt1.o: src/x86_64/crt1.asm
	npkasm -f elf64 -DSHARED $< -o $@

$(OUT)/loader_entry.o: src/x86_64/loader.asm
	npkasm -f elf64 $< -o $@

$(OUT)/ld-npk.so.1: $(OUT)/loader_entry.o build/O2/pic/loader.o
	npkld -shared -Bsymbolic -z text -z now -z relro -z defs -e _start -soname ld-npk.so.1 -o $@ $^

$(OUT)/libnpkc.so.1: $(SHARED) $(OUT)/floor.o $(OUT)/fenv.o $(OUT)/thread_entry.o
	npkld -shared -Bsymbolic -z text -z now -z relro --hash-style=both -soname libnpkc.so.1 -o $@ $^
