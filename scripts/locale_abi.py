"""Static data for the two built-in locale profiles and their C interfaces."""

CATEGORIES = "LC_CTYPE LC_NUMERIC LC_TIME LC_COLLATE LC_MONETARY LC_MESSAGES".split()


def strings(name, rows):
    for i, text in enumerate(rows):
        print(f'@{name}_{i} = private constant [{len(text)+1} x i8] c"{text}\\00"')
    entries = ", ".join(f"ptr @{name}_{i}" for i in range(len(rows)))
    print(f"@{name} = internal constant [{len(rows)} x ptr] [{entries}]")


def tables(words):
    # Each immutable locale_t addresses one slot in the name table.
    # The short names at the two ends also serve single-category queries.
    print("@lc_state = internal global { i64, i64 } { i64 0, i64 -1 }")
    names = ["C"]
    for mask in range(1,63):
        names.append(";".join(key+"="+("C.UTF-8" if mask & (1<<i) else "C")
                              for i,key in enumerate(CATEGORIES)))
    strings("lc_names",names+["C.UTF-8"])
    strings("lc_keys",CATEGORIES+["LC_ALL","LANG","POSIX","C.UTF8"])

    # Items 0..43 of LC_TIME use the same words and templates as strftime.
    strings("lc_abbr",[word[:3] for word in words[:19]])
    refs = []
    for first,limit in [(0,7),(7,19)]:
        refs.extend(f"ptr @lc_abbr_{i}" for i in range(first,limit))
        refs.extend(f"ptr getelementptr (i8, ptr @dates, i64 {i*16})" for i in range(first,limit))
    refs.extend(f"ptr getelementptr (i8, ptr @dates, i64 {i})" for i in (304,320))
    refs.extend(f"ptr getelementptr (i8, ptr @dates, i64 {336+32*i})" for i in (4,3,1,5))
    print(f"@lc_time = internal constant [44 x ptr] [{', '.join(refs)}]")
    strings("lc_text",["",".","ANSI_X3.4-1968","UTF-8","-","^[yY]","^[nN]"])
    fields = ", ".join(["ptr @lc_text_1"]+["ptr @lc_text_0"]*9)
    print("@lc_conv = internal global { [10 x ptr], [14 x i8] } "
          f'{{ [10 x ptr] [{fields}], [14 x i8] c"' + "\\7F"*14 + '" }')


# These operations have identical data in C and C.UTF-8. Call the
# same Nitpick entry without consulting or changing the active locale.
def invariant(module, name):
    return module=="ctype" or name in {
        "wctype", "wctrans", "wcscoll", "wcsxfrm",
        "strcoll", "strxfrm", "strcasecmp", "strncasecmp", "strerror",
        "strftime", "wcsftime", "strptime", "strtol", "strtoul",
    }
