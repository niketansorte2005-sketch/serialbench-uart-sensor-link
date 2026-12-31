#include "SerialBench.h"
#include <fstream>
#include <iostream>
#include <vector>
#include <stdexcept>
#include <string>
using namespace serialbench;

class Lab {
    Decoder decoder_;
    Monitor monitor_;
    std::ostream& out_;
public:
    explicit Lab(std::ostream& out): out_(out) {
        out_ << "time_ms,scenario,event,status,boot,seq,adc,accepted,missing,duplicates,stale,invalid,resets\n";
    }
    void log(uint32_t t, const char* scenario, const char* event) {
        const auto& c = monitor_.counts();
        out_ << t << ',' << scenario << ',' << event << ',' << name(monitor_.status(t)) << ',';
        if (monitor_.has_sample()) {
            auto s = monitor_.latest(); out_ << s.boot << ',' << s.seq << ',' << s.adc;
        } else out_ << ",,";
        out_ << ',' << c.accepted << ',' << c.missing << ',' << c.duplicates
             << ',' << c.stale << ',' << c.invalid << ',' << c.resets << '\n';
    }
    void inject(uint32_t t, const char* scenario, const std::vector<uint8_t>& data) {
        Sample sample{};
        bool completed = false;
        for (uint8_t b : data) {
            Parse p = decoder_.feed(b, sample);
            if (p == Parse::None) continue;
            completed = true;
            Event e = p == Parse::SampleReady ? monitor_.accept(sample,t) : monitor_.bad_frame();
            log(t, scenario, name(e));
        }
        if (!completed) log(t, scenario, "no_frame");
    }
    void send(uint32_t t, const char* scenario, Sample s, bool corrupt = false) {
        uint8_t raw[frame_size];
        size_t size = encode(s, raw);
        if (!size) throw std::runtime_error("invalid scenario sample");
        std::vector<uint8_t> bytes(raw, raw + size);
        if (corrupt) bytes[5] = uint8_t(bytes[5] ^ 0x80);
        inject(t, scenario, bytes);
    }
};

int main(int argc, char** argv) {
    if (argc != 2) { std::cerr << "Usage: link_lab TRACE.csv\n"; return 2; }
    std::ofstream out(argv[1]);
    if (!out) { std::cerr << "Cannot open trace output\n"; return 1; }
    Lab lab(out);
    lab.log(0, "startup", "tick");
    lab.send(1000,"first", {1,0,1000,1200});
    lab.send(2000,"steady",{1,1,2000,1280});
    lab.send(2100,"duplicate",{1,1,2000,1280});
    lab.log(3500,"delayed","tick");
    lab.log(5000,"link_silent","tick");
    lab.send(5100,"dropped_packets",{1,4,5100,1520});
    lab.send(6100,"recovery",{1,5,6100,1600});
    lab.send(7100,"corrupt_crc",{1,6,7100,1680},true);
    lab.send(8100,"gap_after_corruption",{1,7,8100,1760});
    lab.send(9100,"old_packet",{1,6,7100,1680});
    lab.send(9200,"recovery",{1,8,9200,1840});
    std::vector<uint8_t> noise(41,0x55); noise.push_back(0);
    lab.inject(9300,"overlong_noise",noise);
    lab.send(10000,"sender_reboot",{2,0,100,1200});
    lab.send(10100,"previous_boot",{1,9,9500,1920});
    lab.send(11000,"reboot_recovery",{2,1,1100,1280});
    lab.log(14000,"cable_disconnected","tick");
    out.flush();
    return out ? 0 : 1;
}
