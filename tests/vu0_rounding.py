"""Verify the generated arithmetic, masked register stores and flags against scalar VU0."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile


EMIT = r'''
}
int main() {
    for (unsigned lanes=1; lanes<=15; ++lanes)
        for (auto op : {40u, 41u, 42u, 44u, 45u, 46u})
            for (auto live : {false,true}) {
                unsigned word=(lanes<<21)|(2u<<16)|(1u<<11)|(3u<<6)|op;
                auto u=upper(word, live, true);
                std::printf("case %u: { %s %s return; }\n",
                    (lanes*64+op)*2+live, u.pre.c_str(), u.post.c_str());
            }
}
'''

CHECK = r'''
#include "ps2/vu_ops.hpp"
#include <random>
#include <cstdio>
#include <cfenv>
#include <cstdlib>
#include <cstring>
using namespace ps2;
using namespace ps2::vuops;
static void emitted(unsigned key, Vu0Regs &r) {
    struct Sink { void set_mac(unsigned, unsigned) {} } fl;
    switch(key) {
        // INSERT
        default: std::abort();
    }
}
int main() {
    std::mt19937 rng(974351);
    constexpr unsigned edges[] = {0,0x80000000,1,0x800001,0x00800000,0x007fffff,
        0x7f7fffff,0x7fffffff,0xff7fffff,0xffffffff,0x7f800000,0x3f800000,0xbf800000,
        0x00800001,0x80000001,0x3f000000};
    int total=0;
    for (int mode : {FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD}) {
        if (std::fesetround(mode)) return 2;
        for (unsigned n=0; n<2048; ++n) {
            Vu0Regs init{};
            init.status=rng()&0xfff;
            init.mac=rng()&0xffff;
            for (unsigned j=0; j<4; ++j) {
                auto sample=[&]() -> unsigned {return n&1 ? rng() : edges[rng()%16];};
                init.acc.w[j]=sample();
                init.vf[1].w[j]=sample();
                init.vf[2].w[j]=sample();
                init.vf[3].w[j]=rng();
            }
            if (n == 0) {
                // OPMSUB.x: the PS2 can represent -(2^64 * 2^64).
                init.acc.w[0] = 0;
                init.vf[1].w[1] = init.vf[2].w[2] = 0x5f800000u;
                // Cancellation and addition of negative zeros have distinct signs.
                init.vf[1].w[0] = 0x3f800000u;
                init.vf[2].w[0] = 0xbf800000u;
                init.vf[1].w[3] = init.vf[2].w[3] = 0x80000000u;
            }
            for (unsigned mask=1; mask<=15; ++mask)
                for (auto op : {40u,41u,42u,44u,45u,46u})
                    for (auto live : {false,true}) {
                        auto got=init, want=init;
                        unsigned dest=op==46 ? 14 : mask;
                        for (unsigned j=0; j<4; ++j) {
                            if (!(dest & (8u>>j))) continue;
                            unsigned a=init.acc.w[j], b=init.vf[1].w[op==46 ? (j+1)%3 : j],
                                     c=init.vf[2].w[op==46 ? (j+2)%3 : j];
                            auto m=fp::mul(b,c);
                            want.vf[3].w[j]=op==40 ? fp::add(b,c) : op==41 ? fp::add(a,m) :
                                op==42 ? m : op==44 ? fp::sub(b,c) : fp::sub(a,m);
                        }
                        flags(want,want.vf[3],dest);
                        if (!live) {
                            want.mac=init.mac;
                            want.status=(want.status&~15u)|(init.status&15u);
                        }
                        emitted((mask*64+op)*2+live,got);
                        ++total;
                        if (std::memcmp(&got.vf[3],&want.vf[3],16) ||
                            got.mac!=want.mac || got.status!=want.status) {
                            std::fprintf(stderr,"mode=%d n=%u mask=%u op=%u live=%u mac=%x/%x status=%x/%x\n",
                                mode,n,mask,op,unsigned(live),got.mac,want.mac,got.status,want.status);
                            for (unsigned j=0; j<4; ++j)
                                if (got.vf[3].w[j]!=want.vf[3].w[j])
                                    std::fprintf(stderr,"lane %u: got %08x, expected %08x\n",j,got.vf[3].w[j],want.vf[3].w[j]);
                            return 1;
                        }
                    }
        }
    }
    std::printf("%d generated VU0 register and flag checks passed\n",total);
}
'''


def verify(tree, compiler, extra):
    with tempfile.TemporaryDirectory() as d:
        cpp=Path(d)/'check.cpp'
        exe=cpp.with_suffix('.exe' if os.name=='nt' else '')
        def build(s):
            cpp.write_text(s,encoding='utf-8')
            subprocess.run([compiler,'-std=c++20','-O2','-ffp-contract=off',*extra,
                            '-I',tree/'runtime/include','-I',tree/'recomp',cpp,'-o',exe],check=True)
        source=(tree/'recomp/vurecomp_gen.cpp').read_text(encoding='utf-8')
        build(source[:source.index('std::string lanes_copy(')]+EMIT)
        code=subprocess.check_output([exe],text=True)
        assert code.count('case ')==180 and code.count('uslow')>=180
        build(CHECK.replace('// INSERT',code))
        subprocess.run([exe],check=True)


if __name__=='__main__':
    verify(Path(sys.argv[1]).resolve(),os.environ.get('CXX','clang++'),sys.argv[2:])
