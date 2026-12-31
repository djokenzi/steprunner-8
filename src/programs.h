// programs.h - 2.0.0 build 3: the preset files as VST2 programs, for MPC OS 3.10.1. That version knows no preset files of a VST plugin (it has no class
// that joins the two; 3.11 has), but it does ask a plugin for its programs. Elsewhere there are none, or each preset would be there twice.
#pragma once
#include <algorithm>
#include <dirent.h>
#include <cstdio>
#include <cstdint>
#include <string>
#include <vector>
namespace pg {
struct Prog { std::string file, name; };
/* "012-Drum Program-Techno Peak 135.xpl" -> "Kit: Techno Peak 135" */
inline std::string title(std::string f)
{
    f.resize(f.size() - 4); std::vector<std::string> p; for (size_t a = 0;;) { const size_t b = f.find('-', a); p.push_back(f.substr(a, b == std::string::npos ? b : b - a)); if (b == std::string::npos) break; a = b + 1; }
    const std::string n = p.back(), d = p.size() > 2 ? p[p.size() - 2] : ""; return (d == "Drum Program" ? "Kit: " : d == "Drum Synth" ? "Synth: " : "") + n;
}
inline std::vector<Prog> list(const std::string &dir)
{
    std::vector<Prog> r; if (DIR *d = opendir(dir.c_str())) { while (dirent64 *e = readdir64(d)) { const std::string f = e->d_name; if (f.size() > 8 && f[0] >= '0' && f[0] <= '9' && !f.compare(f.size() - 4, 4, ".xpl")) r.push_back({dir + "/" + f, title(f)}); } closedir(d); }
    std::sort(r.begin(), r.end(), [](const Prog &a, const Prog &b) { return a.file < b.file; }); if (r.size() > 512) r.resize(512); return r;
}
/* our own chunk out of a preset file: <state64>, a VST2 bank ("CcnK", "FBCh") with the chunk at 160. Empty: not readable */
inline std::string chunk(const std::string &file)
{
    std::string s; if (FILE *h = fopen(file.c_str(), "rb")) { char k[4096]; size_t n; while ((n = fread(k, 1, sizeof k, h)) > 0 && s.size() < (4u << 20)) s.append(k, n); fclose(h); } size_t a = s.find("<state64>"); const size_t z = s.find("</state64>"); if (a == std::string::npos || z == std::string::npos || z < a) return {};
    std::string b; uint32_t v = 0; int n = 0; for (a += 9; a < z; ++a) { const char c = s[a]; const int k = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1; if (k < 0) continue; v = v << 6 | (uint32_t)k; n += 6; if (n >= 8) { n -= 8; b += (char)(v >> n & 255); } }
    if (b.size() < 164 || b.compare(0, 4, "CcnK") || b.compare(8, 4, "FBCh")) return {}; size_t len = 0; for (int i = 156; i < 160; ++i) len = len << 8 | (uint8_t)b[(size_t)i]; if (len > b.size() - 160) return {};
    b = b.substr(160, len); return b.substr(0, b.find('\0'));
}
}
