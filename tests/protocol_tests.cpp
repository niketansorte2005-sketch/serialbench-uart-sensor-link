#include "SerialBench.h"
#include <iostream>
#include <vector>
#include <cstdlib>
using namespace serialbench;
#define CHECK(x) do { if (!(x)) { std::cerr << __func__ << ":" << __LINE__ << ": " << #x << "\n"; std::exit(1); } } while(0)
Parse feed(Decoder& d, const Sample& s, Sample& out, bool corrupt=false) {
    uint8_t bytes[frame_size]; size_t n=encode(s,bytes); CHECK(n==frame_size);
    if(corrupt) bytes[5]^=0x80;
    Parse p=Parse::None;
    for(size_t i=0;i<n;++i) { p=d.feed(bytes[i],out); if(i+1<n) CHECK(p==Parse::None); }
    return p;
}
void crc_reference() { const uint8_t s[]={'1','2','3','4','5','6','7','8','9'}; CHECK(crc16(s,9)==0x29b1); }
void codec_round_trip() {
    Decoder d; Sample out{};
    for(uint32_t i=0;i<4096;++i) {
        Sample s{uint16_t(i*17),uint16_t(i*31),i*0x01010101u,uint16_t(i)};
        CHECK(feed(d,s,out)==Parse::SampleReady);
        CHECK(out.boot==s.boot && out.seq==s.seq && out.uptime_ms==s.uptime_ms && out.adc==s.adc);
    }
    uint8_t buf[frame_size]; CHECK(encode({1,2,3,4096},buf)==0);
}
void damaged_frame_recovery() {
    Decoder d; Sample out{};
    CHECK(feed(d,{1,2,0,400},out,true)==Parse::BadFrame);
    CHECK(feed(d,{1,3,0,401},out)==Parse::SampleReady);
    CHECK(out.seq==3);
}
void malformed_and_overflow() {
    Decoder d; Sample out{};
    CHECK(d.feed(0,out)==Parse::None);
    CHECK(d.feed(15,out)==Parse::None); CHECK(d.feed(9,out)==Parse::None);
    CHECK(d.feed(0,out)==Parse::BadFrame);
    for(int i=0;i<200;++i) CHECK(d.feed(0x55,out)==Parse::None);
    CHECK(d.feed(0,out)==Parse::BadFrame);
    CHECK(feed(d,{1,4,9,400},out)==Parse::SampleReady);
}
void missing_delimiter() {
    Decoder d; Sample out{}; uint8_t bytes[frame_size];
    encode({1,2,0,233},bytes);
    for(size_t i=0;i<frame_size-1;++i) CHECK(d.feed(bytes[i],out)==Parse::None);
    CHECK(feed(d,{1,3,4,456},out)==Parse::BadFrame);
    CHECK(feed(d,{1,4,7,678},out)==Parse::SampleReady);
}
void monitor_recovery() {
    Monitor m; CHECK(m.status(0)==Status::Waiting);
    CHECK(m.accept({1,0,200,100},200)==Event::Accepted);
    CHECK(m.status(200)==Status::Degraded);
    m.accept({1,1,1200,200},1200); CHECK(m.status(1200)==Status::Healthy);
    CHECK(m.status(2699)==Status::Healthy); CHECK(m.status(2700)==Status::Degraded);
    CHECK(m.status(4200)==Status::Offline);
    CHECK(m.accept({1,4,4400,300},4400)==Event::Gap); CHECK(m.counts().missing==2);
    CHECK(m.status(4400)==Status::Degraded); m.accept({1,5,5400,400},5400);
    CHECK(m.status(5400)==Status::Healthy); m.bad_frame(); CHECK(m.status(5400)==Status::Degraded);
}
void stale_does_not_refresh() {
    Monitor m; m.accept({1,1,0,0},0); m.accept({1,2,1000,20},1000);
    CHECK(m.accept({1,2,1000,20},3800)==Event::Duplicate);
    CHECK(m.accept({1,1,0,0},3900)==Event::Stale);
    CHECK(m.status(4000)==Status::Offline && m.latest().adc==20);
    CHECK(m.counts().duplicates==1 && m.counts().stale==1);
}
void boot_change_and_wrap() {
    Monitor m; m.accept({65535,65535,0,10},0);
    CHECK(m.accept({65535,0,1000,11},1000)==Event::Accepted);
    CHECK(m.counts().missing==0);
    CHECK(m.accept({0,0,4,12},2000)==Event::NewBoot);
    CHECK(m.status(2000)==Status::Degraded && m.counts().resets==1);
    CHECK(m.accept({65535,1,2000,13},2100)==Event::Stale);
    CHECK(m.latest().adc==12);
    CHECK(m.accept({0,32768,5,14},2200)==Event::Stale);
}
void clock_wrap() {
    Monitor m; m.accept({1,0,0,5},UINT32_MAX-1400);
    m.accept({1,1,1000,6},UINT32_MAX-400);
    CHECK(m.status(500)==Status::Healthy);
    CHECK(m.status(1100)==Status::Degraded);
    CHECK(m.status(2600)==Status::Offline);
}
void invalid_sample() {
    Monitor m; CHECK(m.accept({1,0,0,5000},0)==Event::BadFrame);
    CHECK(!m.has_sample() && m.counts().invalid==1);
}
int main() {
    void (*tests[])()={crc_reference,codec_round_trip,damaged_frame_recovery,malformed_and_overflow,
    missing_delimiter,monitor_recovery,stale_does_not_refresh,boot_change_and_wrap,clock_wrap,invalid_sample};
    for(auto t:tests) t();
    std::cout << "10 protocol and monitor test groups passed (including 4096 codec round trips)\n";
}
