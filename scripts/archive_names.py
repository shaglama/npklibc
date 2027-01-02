"""Keep the library's names apart from the program's in a static link.

ISO C leaves every name outside its own headers to the program. A program may
define getline or index, and the library must still use its own version. The
build writes the objects of the static archives through this script:

- A name that C17 does not reserve gets a weak symbol, so a definition in the
  program replaces it without an error.
- References within the library go to a second, private symbol with PREFIX.

The shared library binds its own references with -Bsymbolic and needs no change.
"""
from pathlib import Path
import struct
import sys

PREFIX = "__npkc_"
# External names that C17 reserves. A second definition of one is an error.
C17 = set("""
abort abs aligned_alloc asctime at_quick_exit atexit atof atoi atol atoll atomic_flag_clear
atomic_flag_clear_explicit atomic_flag_test_and_set atomic_flag_test_and_set_explicit atomic_signal_fence
atomic_thread_fence bsearch btowc c16rtomb c32rtomb call_once calloc clearerr clock cnd_broadcast cnd_destroy
cnd_init cnd_signal cnd_timedwait cnd_wait ctime difftime div exit fclose feclearexcept fegetenv
fegetexceptflag fegetround feholdexcept feof feraiseexcept ferror fesetenv fesetexceptflag fesetround
fetestexcept feupdateenv fflush fgetc fgetpos fgets fgetwc fgetws fopen fprintf fputc fputs fputwc fputws
fread free freopen fscanf fseek fsetpos ftell fwide fwprintf fwrite fwscanf getc getchar getenv getwc getwchar
gmtime imaxabs imaxdiv isalnum isalpha isblank iscntrl isdigit isgraph islower isprint ispunct isspace isupper
iswalnum iswalpha iswblank iswcntrl iswctype iswdigit iswgraph iswlower iswprint iswpunct iswspace iswupper
iswxdigit isxdigit labs ldiv llabs lldiv localeconv localtime longjmp malloc mblen mbrlen mbrtoc16 mbrtoc32
mbrtowc mbsinit mbsrtowcs mbstowcs mbtowc memchr memcmp memcpy memmove memset mktime mtx_destroy mtx_init
mtx_lock mtx_timedlock mtx_trylock mtx_unlock perror printf putc putchar puts putwc putwchar qsort quick_exit
raise rand realloc remove rename rewind scanf setbuf setjmp setlocale setvbuf signal snprintf sprintf srand
sscanf stderr stdin stdout strcat strchr strcmp strcoll strcpy strcspn strerror strftime strlen strncat
strncmp strncpy strpbrk strrchr strspn strstr strtod strtof strtoimax strtok strtol strtold strtoll strtoul
strtoull strtoumax strxfrm swprintf swscanf system thrd_create thrd_current thrd_detach thrd_equal thrd_exit
thrd_join thrd_sleep thrd_yield time timespec_get tmpfile tmpnam tolower toupper towctrans towlower towupper
tss_create tss_delete tss_get tss_set ungetc ungetwc vfprintf vfscanf vfwprintf vfwscanf vprintf vscanf
vsnprintf vsprintf vsscanf vswprintf vswscanf vwprintf vwscanf wcrtomb wcscat wcschr wcscmp wcscoll wcscpy
wcscspn wcsftime wcslen wcsncat wcsncmp wcsncpy wcspbrk wcsrchr wcsrtombs wcsspn wcsstr wcstod wcstof
wcstoimax wcstok wcstol wcstold wcstoll wcstombs wcstoul wcstoull wcstoumax wcsxfrm wctob wctomb wctrans
wctype wmemchr wmemcmp wmemcpy wmemmove wmemset wprintf wscanf
""".split())
# Each of these also exists for float and long double.
C17 |= {name + suffix for suffix in ("", "f", "l") for name in """
acos acosh asin asinh atan atan2 atanh cabs cacos cacosh carg casin casinh catan catanh cbrt ccos ccosh ceil
cexp cimag clog conj copysign cos cosh cpow cproj creal csin csinh csqrt ctan ctanh erf erfc exp exp2 expm1
fabs fdim floor fma fmax fmin fmod frexp hypot ilogb ldexp lgamma llrint llround log log10 log1p log2 logb
lrint lround modf nan nearbyint nextafter nexttoward pow remainder remquo rint round scalbln scalbn sin sinh
sqrt tan tanh tgamma trunc
""".split()}

SECTION = struct.Struct("<IIQQQQIIQQ")
SYMBOL = struct.Struct("<IBBHQQ")
SYMTAB, WEAK, HIDDEN = 2, 2, 2


def belongs_to_program(name):
    """C17 7.1.3 also reserves names with a leading underscore. The startup
    object calls main, which only the program defines."""
    return bool(name) and not name.startswith("_") and name not in C17 and name != "main"


def separate(data):
    """Return the relocatable ELF64 object with the two sets of names."""
    if data[:6] != b"\x7fELF\x02\x01" or data[16:18] != b"\x01\x00":
        raise ValueError("not a little-endian ELF64 object")
    data = bytearray(data)
    table, = struct.unpack_from("<Q", data, 0x28)
    size, count = struct.unpack_from("<HH", data, 0x3A)
    if size != SECTION.size or not count:
        raise ValueError("unexpected section table")
    sections = [list(SECTION.unpack_from(data, table + i * size)) for i in range(count)]
    at = [i for i, s in enumerate(sections) if s[1] == SYMTAB]
    if len(at) != 1:
        raise ValueError("expected one symbol table")
    symtab = sections[at[0]]
    strtab = sections[symtab[6]]
    names = bytearray(data[strtab[4]:strtab[4] + strtab[5]])
    symbols = [list(SYMBOL.unpack_from(data, symtab[4] + i * SYMBOL.size))
               for i in range(symtab[5] // SYMBOL.size)]
    added = []
    for symbol in symbols[symtab[7]:]:  # the globals follow the locals
        name = bytes(names[symbol[0]:names.index(0, symbol[0])]).decode()
        if not belongs_to_program(name):
            continue
        if symbol[3]:  # defined here
            added.append([symbol[0], WEAK << 4 | symbol[1] & 15, *symbol[2:]])
            symbol[2] = HIDDEN
        symbol[0] = len(names)
        names += (PREFIX + name).encode() + b"\0"
    for section, body in ((symtab, b"".join(SYMBOL.pack(*s) for s in symbols + added)), (strtab, names)):
        data += bytes(-len(data) % 8)
        section[4], section[5] = len(data), len(body)
        data += body
    data += bytes(-len(data) % 8)
    struct.pack_into("<Q", data, 0x28, len(data))
    return bytes(data + b"".join(SECTION.pack(*s) for s in sections))


if __name__ == "__main__":
    target = Path(sys.argv[1])
    target.mkdir(parents=True, exist_ok=True)
    for source in map(Path, sys.argv[2:]):
        (target / source.name).write_bytes(separate(source.read_bytes()))
