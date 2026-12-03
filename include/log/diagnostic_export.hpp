#pragma once
#include <filesystem>
#include <fstream>
#include <mutex>
#include <deque>
#include <string>
#include <system_error>
#include <vector>
#include <algorithm>
namespace akira::log::diagnostic {
inline std::mutex mutex;
inline std::deque<std::string> samples;
inline void sample(std::string numericMetrics) {
    std::lock_guard lock(mutex);
    if (samples.size() == 120) samples.pop_front();
    samples.push_back(std::move(numericMetrics));
}
// Deliberately exclude raw configuration, PSN tokens, addresses and console names.
inline bool exportReport(const std::filesystem::path& logs, const std::filesystem::path& output,
                         const std::string& version) {
    std::error_code ec;
    std::filesystem::create_directories(output.parent_path(), ec);
    if (ec) return false;
    auto temp = output; temp += ".tmp";
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << "Akira diagnostic\nBuild: " << version << "\nMetrics are software measurements, not input-to-photon latency.\n";
    { std::lock_guard lock(mutex);
      if (samples.empty()) out << "No stream samples captured in this app run.\n";
      for (const auto& line : samples) out << line << '\n'; }
    std::vector<std::filesystem::path> files;
    for (std::filesystem::directory_iterator it(logs, ec), end; !ec && it != end; it.increment(ec)) {
        if (it->is_regular_file(ec) && !it->is_symlink(ec) && it->path().extension() == ".log") files.push_back(it->path());
    }
    std::sort(files.begin(), files.end());
    if (files.size()>8) files.erase(files.begin(), files.end()-8);
    for (const auto& file : files) {
        std::ifstream in(file, std::ios::binary);
        in.seekg(0,std::ios::end); std::streamoff length=in.tellg();
        if (length<0) continue;
        in.seekg(length>65536 ? length-std::streamoff(65536) : std::streamoff(0));
        std::string line;
        if (length>65536) std::getline(in,line);
        while (std::getline(in,line)) {
            // Only boolean/numeric HOME traces; never export arbitrary log text.
            for (const char* marker : {"HOME: physical edge pressed=", "HOME: mapped pressed="}) {
                auto at=line.find(marker);
                if (at!=std::string::npos) {
                    auto text=line.substr(at);
                    bool safe=std::all_of(text.begin()+std::char_traits<char>::length(marker),text.end(),
                        [](unsigned char c){ return (c>='0'&&c<='9') || c==' ' || c=='=' || c=='P' || c=='S' || c=='m' || c=='a' || c=='p' || c=='e' || c=='d' || c=='-' || c=='r'; });
                    if(safe) out << text << '\n';
                }
            }
        }
    }
    out.flush(); bool ok=bool(out);out.close();
    if (!ok) { std::filesystem::remove(temp,ec); return false; }
    std::filesystem::rename(temp,output,ec);
    return !ec;
}
}
