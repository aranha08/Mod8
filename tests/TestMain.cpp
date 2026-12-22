#include "TestFramework.h"

#include <cstring>

int main (int argc, char** argv)
{
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int run = 0;
    for (auto& t : mod8test::registry())
    {
        if (filter != nullptr && std::strstr (t.name, filter) == nullptr)
            continue;
        const int before = mod8test::failures();
        std::printf ("[ RUN  ] %s\n", t.name);
        t.fn();
        std::printf ("%s %s\n", mod8test::failures() == before ? "[  OK  ]" : "[ FAIL ]", t.name);
        ++run;
    }
    std::printf ("\n%d tests, %d failed checks\n", run, mod8test::failures());
    return mod8test::failures() == 0 ? 0 : 1;
}
