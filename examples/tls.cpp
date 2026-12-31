// A freestanding C++ caller needs no C++ library for these local objects.
extern "C" long write(int, const void *, unsigned long);
struct Letter {
    char value;
    ~Letter() { write(1, &value, 1); }
};

extern "C" int main()
{
    static thread_local Letter end{'\n'};
    static thread_local Letter second{'K'};
    static thread_local Letter first{'O'};
    return first.value == 'O' && second.value == 'K' && end.value == '\n' ? 0 : 1;
}
