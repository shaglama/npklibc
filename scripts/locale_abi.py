"""Build locale data once. The target never needs the host locale archive."""
import json
from pathlib import Path

CATEGORIES = "LC_CTYPE LC_NUMERIC LC_TIME LC_COLLATE LC_MONETARY LC_MESSAGES".split()


def strings(name, rows):
    for i, text in enumerate(rows):
        data = text.encode("utf-8")
        if b"\0" in data:
            raise ValueError("embedded NUL in locale data")
        encoded = "".join(f"\\{b:02X}" for b in data)
        print(f'@{name}_{i} = private constant [{len(data)+1} x i8] c"{encoded}\\00"')
    entries = ", ".join(f"ptr @{name}_{i}" for i in range(len(rows)))
    print(f"@{name} = internal constant [{len(rows)} x ptr] [{entries}]")


def tables(words):
    spec = json.loads(Path("data/en_US.json").read_text())
    # A handle is an address derived from this table, which also holds the
    # interned catalog selectors. Compose category names on demand instead
    # of embedding 729 mostly identical strings.
    print("@process_locale = internal global i64 0, align 8")
    print("@lc_slots = internal global [4096 x i64] zeroinitializer")
    print("@lc_reply = internal thread_local(initialexec) global [384 x i8] zeroinitializer")
    strings("lc_names", ["C","C.UTF-8",spec["name"]])
    strings("lc_keys",CATEGORIES+["LC_ALL","LANG","POSIX","C.UTF8",spec["name"].replace("-","")])

    # Items 0..43 of LC_TIME use the same words and templates as strftime.
    strings("lc_abbr",[word[:3] for word in words[:19]])
    refs = []
    for first,limit in [(0,7),(7,19)]:
        refs.extend(f"ptr @lc_abbr_{i}" for i in range(first,limit))
        refs.extend(f"ptr getelementptr (i8, ptr @dates, i64 {i*16})" for i in range(first,limit))
    refs.extend(f"ptr getelementptr (i8, ptr @dates, i64 {i})" for i in (304,320))
    refs.extend(f"ptr getelementptr (i8, ptr @dates, i64 {336+32*i})" for i in (4,3,1,5))
    print(f"@lc_time = internal constant [44 x ptr] [{', '.join(refs)}]")
    strings("lc_text",["",".","ANSI_X3.4-1968","UTF-8","-","^[yY]","^[nN]",
                       spec["decimal"],spec["thousands"],bytes(spec["grouping"]).decode("ascii"),
                       spec["international"],spec["currency"],spec["negative"],
                       "-"+spec["currency"],spec["yes"],spec["no"]])
    for i in range(4):
        refs = [7,8,9] if i&1 else [1,0,0]
        refs += [10,11,7,8,9,0,12] if i&2 else [0]*7
        fields = ", ".join(f"ptr @lc_text_{j}" for j in refs)
        digits = spec["fraction_digits"]
        values = [digits,digits,1,0,1,0,1,1,1,1,1,1,1,1] if i&2 else [127]*14
        data = "".join(f"\\{b:02X}" for b in values)
        print(f'@lc_conv_{i} = internal global {{ [10 x ptr], [14 x i8] }} '
              f'{{ [10 x ptr] [{fields}], [14 x i8] c"{data}" }}')
    print("@lc_conv = internal constant [4 x ptr] [ptr @lc_conv_0, ptr @lc_conv_1, ptr @lc_conv_2, ptr @lc_conv_3]")


# These operations have identical data in C and C.UTF-8. Call the
# same Nitpick entry without consulting or changing the active locale.
def invariant(module, name):
    return (module=="ctype" and name not in {"isascii", "toascii"}) or name in {
        "wctype", "wctrans", "wcscoll", "wcsxfrm",
        "strcoll", "strxfrm", "strcasecmp", "strncasecmp", "strerror",
        "strftime", "wcsftime", "strptime", "strtol", "strtoul",
    }
