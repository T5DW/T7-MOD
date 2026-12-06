#include "../build_profiles.cpp"
#include <cassert>
#include <iostream>

int main()
{
    using namespace BuildProfiles;
    assert(Identify(0x55d6edba, 0xf2fc000) == Kind::Aug21);
    assert(Identify(0x55de9142, 0xf573000) == Kind::Aug26);
    assert(Identify(0x55de9143, 0xf573000) == Kind::Unknown);
    assert(Identify(0x55de9142, 0x1000) == Kind::Unknown);
    assert(Rva(Kind::Aug21, 0x53e420) == 0x53e420);
    assert(Rva(Kind::Aug26, 0x53e420) == 0x53e4a0);
    assert(Rva(Kind::Aug26, 0x4d4db0) == 0x4d4e30);
    assert(Rva(Kind::Aug21, 0x3a4230) == 0x3a4230);
    assert(Rva(Kind::Aug26, 0x3a4230) == 0x3a4220);
    assert(Rva(Kind::Aug26, 0x56ca90) == 0);
    assert(Rva(Kind::Aug26, 0xc4b7030) == 0);
    assert(Rva(Kind::Unknown, 0x53e420) == 0);
    assert(Current() == Kind::Unknown && !Verified() && Address(0x53e420) == 0);
    std::cout << "PASS build profiles: distinct metadata, per-build core mapping, no unported "
                 "bot/data address, unknown build disabled\n";
}
