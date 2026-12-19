#include "../radio-review/ProvisionPacket.hpp"
#include <cassert>
#include <iostream>
#include <fstream>
#include <iterator>
#include <vector>
using namespace koko::radio;
int main(int argc,char** argv){
    assert(argc==2);
    std::ifstream input(argv[1],std::ios::binary);
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(input)),{});
    assert(!data.empty());
    ProvisionPacket parser;Provision p{};
    for(std::size_t i=0;i<data.size();++i){
        auto r=parser.feed(data[i],100,p);
        assert(r==(i==data.size()-1?ProvisionPacket::Result::accepted:ProvisionPacket::Result::waiting));
    }
    assert(p.port==5081&&p.ssidSize==8&&p.passSize==8&&p.caSize==3&&p.clock.trusted);
    assert(std::string_view(p.ssid.data(),p.ssidSize)=="test-net");
    auto corrupt=data;corrupt.back()^=1;
    for(std::size_t i=0;i<corrupt.size();++i){
        auto r=parser.feed(corrupt[i],101,p);
        assert(r==(i==corrupt.size()-1?ProvisionPacket::Result::rejected:ProvisionPacket::Result::waiting));
    }
    assert(p.ssidSize==0&&!p.clock.trusted);
    assert(parser.feed('K',102,p)==ProvisionPacket::Result::waiting);
    assert(parser.expired(2102));
    assert(parser.feed('2',2102,p)==ProvisionPacket::Result::rejected);
    assert(parser.feed('X',2103,p)==ProvisionPacket::Result::rejected);
    std::cout<<"PASS exact Python/C++ provisioning bytes, CRC, timeout, invalid magic, wipe\n";
}
