// SPDX-License-Identifier: AGPL-3.0-or-later
#include "Deck.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <locale>
#include <sstream>

namespace spice
{
std::string lower (std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c = (char) (c + 32); return s; }
std::string upper (std::string s) { for (auto& c : s) if (c >= 'a' && c <= 'z') c = (char) (c - 32); return s; }

// ------------------------------------------------------------------ numbers
// Read and written with a point whatever the computer's own habit is: a host may have set a decimal comma for everything inside it
struct In : std::istringstream { explicit In (const std::string& s) : std::istringstream (s) { imbue (std::locale::classic()); } };
static bool digit (char c) { return c >= '0' && c <= '9'; }
static bool letter (char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

static double suffix (const std::string& s, size_t& used)      // what "k", "meg", "u" stand for
{
    used = 0; if (s.empty()) return 1;
    const auto l = lower (s.substr (0, 3));
    if (l == "meg") { used = 3; return 1e6; }
    if (l == "mil") { used = 3; return 25.4e-6; }
    if (s.rfind ("\xc2\xb5", 0) == 0 || s.rfind ("\xce\xbc", 0) == 0) { used = 2; return 1e-6; }      // the micro sign, and the Greek letter that looks the same
    if (s[0] == '\xb5') { used = 1; return 1e-6; }                                                     // from an old file
    used = 1;
    switch (l[0])
    {
        case 't': return 1e12; case 'g': return 1e9; case 'k': return 1e3; case 'm': return 1e-3;
        case 'u': return 1e-6; case 'n': return 1e-9; case 'p': return 1e-12; case 'f': return 1e-15;
        default: used = 0; return 1;
    }
}

bool number (const std::string& word, double& out)
{
    size_t i = 0, figures = 0; const size_t n = word.size(); const auto run = [&] { while (i < n && digit (word[i])) { ++i; ++figures; } };
    if (i < n && (word[i] == '-' || word[i] == '+')) ++i; run(); if (i < n && word[i] == '.') { ++i; run(); } if (figures == 0) return false;
    if (i + 1 < n && (word[i] == 'e' || word[i] == 'E')) { size_t j = i + 1; if (word[j] == '-' || word[j] == '+') ++j; if (j < n && digit (word[j])) { i = j; run(); } }
    In in (word.substr (0, i)); double x = 0; in >> x; if (in.fail() || ! std::isfinite (x)) return false;
    size_t used; const std::string rest = word.substr (i); const double k = suffix (rest, used); x *= k; i = used;
    if (used > 0) for (double place = 0.1; i < rest.size() && digit (rest[i]); ++i, place *= 0.1) x += (word[0] == '-' ? -1 : 1) * (rest[i] - '0') * place * k;      // 4k7
    while (i < rest.size()) if (letter (rest[i])) ++i; else if (rest.compare (i, 2, "\xce\xa9") == 0) i += 2; else if (rest.compare (i, 3, "\xe2\x84\xa6") == 0) i += 3; else return false;      // the F of 22nF, the ohm sign. Anything else and it isn't one number
    out = x; return true;
}

std::string write (double v)
{
    static const std::pair<double, const char*> steps[] = { { 1e12, "t" }, { 1e9, "g" }, { 1e6, "meg" }, { 1e3, "k" }, { 1, "" }, { 1e-3, "m" }, { 1e-6, "u" }, { 1e-9, "n" }, { 1e-12, "p" }, { 1e-15, "f" } };
    const auto three = [] (double x) { std::ostringstream o; o.imbue (std::locale::classic()); o.precision (3); o << x; return o.str(); };
    if (v == 0) return "0";
    for (const auto& [k, name] : steps) if (std::abs (v) >= k * 0.9995) return three (v / k) + name;
    return three (v);
}

// ------------------------------------------------------------------ values with knobs in them
double Expr::fixed() const
{
    double s[24]; int n = 0;
    for (const auto& c : code)
    {
        switch (c.op)
        {
            case Num:  s[n++] = c.x; break;
            case Knob: s[n++] = 0; break;
            case Add:  --n; s[n - 1] += s[n]; break;
            case Sub:  --n; s[n - 1] -= s[n]; break;
            case Mul:  --n; s[n - 1] *= s[n]; break;
            case Div:  --n; s[n - 1] /= std::abs (s[n]) < 1e-30 ? 1e-30 : s[n]; break;
            case Pow:  --n; s[n - 1] = s[n - 1] > 0 ? std::pow (s[n - 1], s[n]) : 0; break;
            case Min:  --n; s[n - 1] = std::min (s[n - 1], s[n]); break;
            case Max:  --n; s[n - 1] = std::max (s[n - 1], s[n]); break;
            case Neg:  s[n - 1] = -s[n - 1]; break;
            case Exp:  s[n - 1] = std::exp (std::clamp (s[n - 1], -690.0, 690.0)); break;
            case Ln:   s[n - 1] = std::log (std::max (s[n - 1], 1e-300)); break;
            case Sqrt: s[n - 1] = std::sqrt (std::max (s[n - 1], 0.0)); break;
            case Abs:  s[n - 1] = std::abs (s[n - 1]); break;
        }
    }
    return n > 0 ? s[0] : 0;
}

namespace
{
const char* const kKnobs[kVars] = { "res", "drive", "shape", "cut", "amount", "tone", "bend1", "bend2", "bend3", "bend4", "wheel" };
int knobOf (const std::string& w) { for (int k = 0; k <= vTone; ++k) if (lower (w) == kKnobs[k]) return k; throw std::string ("there is no knob called " + w + ": cut, res, drive, shape, amount or tone"); }

struct Reader       // recursive descent; throws a plain sentence when it doesn't understand
{
    const std::string& t; const std::map<std::string, Expr>& params; size_t i = 0; Expr out; int depth = 0;
    Reader (const std::string& text, const std::map<std::string, Expr>& p) : t (text), params (p) {}
    void skip() { while (i < t.size() && std::isspace ((unsigned char) t[i])) ++i; }
    bool eat (char c) { skip(); if (i < t.size() && t[i] == c) { ++i; return true; } return false; }
    void op (Expr::Op o) { out.code.push_back ({ o }); }
    void all() { sum(); skip(); if (i < t.size()) throw std::string ("I don't understand \"" + t.substr (i) + "\" in {" + t + "}"); }
    void sum() { if (++depth > 18) throw std::string ("too many brackets"); product(); for (;;) { if (eat ('+')) { product(); op (Expr::Add); } else if (eat ('-')) { product(); op (Expr::Sub); } else break; } --depth; }
    void product() { sign(); for (;;) { skip(); if (i + 1 < t.size() && t[i] == '*' && t[i + 1] == '*') break; if (eat ('*')) { sign(); op (Expr::Mul); } else if (eat ('/')) { sign(); op (Expr::Div); } else break; } }
    void sign() { if (eat ('-')) { sign(); op (Expr::Neg); } else { eat ('+'); power(); } }
    void power() { atom(); skip(); if (i + 1 < t.size() && t[i] == '*' && t[i + 1] == '*') { i += 2; sign(); op (Expr::Pow); } else if (eat ('^')) { sign(); op (Expr::Pow); } }
    void atom()
    {
        skip(); if (i >= t.size()) throw std::string ("something is missing in {" + t + "}");
        if (eat ('(')) { sum(); if (! eat (')')) throw std::string ("a bracket isn't closed in {" + t + "}"); return; }
        if (std::isdigit ((unsigned char) t[i]) || t[i] == '.')
        {
            size_t j = i; while (j < t.size() && (std::isalnum ((unsigned char) t[j]) || (unsigned char) t[j] >= 0x80 || t[j] == '.' || ((t[j] == '-' || t[j] == '+') && j > i && (t[j - 1] == 'e' || t[j - 1] == 'E') && j + 1 < t.size() && std::isdigit ((unsigned char) t[j + 1])))) ++j;
            double x = 0; if (! number (t.substr (i, j - i), x)) throw std::string ("\"" + t.substr (i, j - i) + "\" isn't a number"); i = j; out.code.push_back ({ Expr::Num, x }); return;
        }
        size_t j = i; while (j < t.size() && (std::isalnum ((unsigned char) t[j]) || t[j] == '_')) ++j;
        if (j == i) throw std::string ("I don't understand \"" + t.substr (i, 1) + "\" in {" + t + "}");
        const auto w = lower (t.substr (i, j - i)); i = j;
        static const std::pair<const char*, Expr::Op> one[] = { { "exp", Expr::Exp }, { "ln", Expr::Ln }, { "log", Expr::Ln }, { "sqrt", Expr::Sqrt }, { "abs", Expr::Abs } }, two[] = { { "min", Expr::Min }, { "max", Expr::Max }, { "pow", Expr::Pow } };
        for (const auto& [name, o] : one) if (w == name) { if (! eat ('(')) throw std::string (w + " needs brackets"); sum(); if (! eat (')')) throw std::string ("a bracket isn't closed in {" + t + "}"); op (o); return; }
        for (const auto& [name, o] : two) if (w == name) { if (! eat ('(')) throw std::string (w + " needs brackets"); sum(); if (! eat (',')) throw std::string (w + " needs two values"); sum(); if (! eat (')')) throw std::string ("a bracket isn't closed in {" + t + "}"); op (o); return; }
        const auto p = params.find (w); if (p == params.end()) for (int k = 0; k < kVars; ++k) if (w == kKnobs[k]) { out.code.push_back ({ Expr::Knob, 0, k }); out.uses |= 1u << k; return; }
        if (w == "pi" && p == params.end()) { out.code.push_back ({ Expr::Num, 3.14159265358979 }); return; }
        if (p == params.end()) throw std::string ("there is no \"" + w + "\": use .param, or one of the knobs res, drive, shape, cut, amount, tone, wheel");
        for (const auto& c : p->second.code) out.code.push_back (c); out.uses |= p->second.uses;
        if (out.code.size() > 400) throw std::string ("that value is too long");
    }
};

int stackNeeded (const Expr& e) { int n = 0, most = 0; for (const auto& c : e.code) { n += c.op <= Expr::Knob ? 1 : (c.op == Expr::Neg || c.op >= Expr::Exp) ? 0 : -1; most = std::max (most, n); } return most; }

Expr value (std::string w, const std::map<std::string, Expr>& params)
{
    double x; if (number (w, x)) return Expr (x);
    if (! w.empty() && w.front() == '{') w = w.substr (1, w.size() >= 2 && w.back() == '}' ? w.size() - 2 : std::string::npos);
    if (w.empty()) throw std::string ("a value is missing");
    Reader r (w, params); r.all(); if (stackNeeded (r.out) > 22) throw std::string ("too many brackets");
    if (r.out.uses == 0) return Expr (r.out.fixed());
    return r.out;
}

// words, with {values} kept whole and "LIM = 9" made into "lim=9"
std::vector<std::string> words (const std::string& s)
{
    std::vector<std::string> w; std::string now; int deep = 0;
    const auto flush = [&] { if (! now.empty()) w.push_back (now); now.clear(); };
    for (char c : s)
    {
        if (c == '{') ++deep; if (deep > 0) { now += c; if (c == '}') --deep; continue; }
        if (std::isspace ((unsigned char) c) || c == ',' || c == '(' || c == ')') flush(); else if (c == '=') { flush(); now = "="; flush(); } else now += c;
    }
    flush(); std::vector<std::string> out;
    for (size_t i = 0; i < w.size(); ++i) if (w[i] == "=" && ! out.empty() && i + 1 < w.size()) { out.back() = lower (out.back()) + "=" + w[i + 1]; ++i; } else out.push_back (w[i]);
    return out;
}

struct Line { int no; std::string text, note; };
struct Sub { std::vector<std::string> ports; std::vector<Line> lines; };

const std::pair<const char*, int> kSignals[] = { { "SUPPLY", sSupply }, { "OSCA", sOscA }, { "OSCB", sOscB }, { "SUB", sSub }, { "NOISE", sNoise }, { "CUT", sCut }, { "AMP", sAmp }, { "IN", sIn }, { "KEY", sKey }, { "LFO", sLfo }, { "HUM", sHum },
    { "ACCENT", sAccent }, { "PINK", sPink }, { "SQ1", sSq1 }, { "SQ2", sSq2 }, { "SQ3", sSq3 }, { "SQ4", sSq4 }, { "SQ5", sSq5 }, { "SQ6", sSq6 }, { "CHOKE", sChoke }, { "WIRE1", sWire1 }, { "WIRE2", sWire2 }, { "WIRE3", sWire3 }, { "WIRE4", sWire4 },
    { "TRIG", sTrig }, { "WHITE", sWhite }, { "KEY2", sKey2 } };
} // namespace

// ------------------------------------------------------------------ the parts bin
static Model make (const char* name, const char* type, std::map<std::string, double> p) { return { name, type, std::move (p) }; }
const std::vector<Model>& bin()
{
    static const std::vector<Model> all {
        // The numbers are typical ones, as the data sheets give them: gain, leakage, how soon it opens, its own capacitance. Real ones differ from
        // one to the next far more than these do from the data sheet. The OC44 was measured: Holmes, Holters and van Walstijn, DAFx 2017. The valves
        // use Norman Koren's formula (1996), and land on the working points in the valve handbooks.
        // transistors, NPN: silicon, then germanium, which leaks and gives in early
        make ("2N3904", "NPN", { { "IS", 6.734e-15 }, { "BF", 416 }, { "BR", 0.737 }, { "VAF", 74 }, { "CJE", 4.5e-12 }, { "CJC", 3.6e-12 } }),
        make ("2N2222A", "NPN", { { "IS", 1.4e-14 }, { "BF", 220 }, { "BR", 6 }, { "VAF", 75 }, { "CJE", 2.2e-11 }, { "CJC", 7.3e-12 } }),
        make ("BC547B", "NPN", { { "IS", 2.4e-14 }, { "BF", 300 }, { "BR", 8 }, { "VAF", 63 }, { "CJE", 1.35e-11 }, { "CJC", 3.7e-12 } }),
        make ("BC109C", "NPN", { { "IS", 1.8e-14 }, { "BF", 650 }, { "BR", 3 }, { "VAF", 80 }, { "CJE", 1.3e-11 }, { "CJC", 4e-12 } }),
        make ("BC547C", "NPN", { { "IS", 2.4e-14 }, { "BF", 520 }, { "BR", 8 }, { "VAF", 52 }, { "CJE", 1.35e-11 }, { "CJC", 3.7e-12 } }),
        make ("2N5088", "NPN", { { "IS", 5.9e-15 }, { "BF", 450 }, { "BR", 1.3 }, { "VAF", 62 }, { "CJE", 5e-12 }, { "CJC", 4e-12 } }),
        make ("MPSA18", "NPN", { { "IS", 3.4e-14 }, { "BF", 1000 }, { "BR", 5 }, { "VAF", 45 }, { "CJE", 8e-12 }, { "CJC", 3e-12 } }),
        make ("MPSA13", "NPN", { { "IS", 3.2e-13 }, { "NF", 2 }, { "NR", 2 }, { "BF", 10000 }, { "BR", 10 }, { "VAF", 60 }, { "CJE", 1e-11 }, { "CJC", 7e-12 } }),
        make ("BC337", "NPN", { { "IS", 4.1e-14 }, { "BF", 290 }, { "BR", 20 }, { "VAF", 145 }, { "CJE", 3.8e-11 }, { "CJC", 1.2e-11 } }),
        make ("BD139", "NPN", { { "IS", 1.5e-13 }, { "BF", 110 }, { "BR", 10 }, { "VAF", 120 }, { "CJE", 9e-11 }, { "CJC", 2.5e-11 } }),
        make ("TIP31", "NPN", { { "IS", 1.5e-12 }, { "BF", 60 }, { "BR", 4 }, { "VAF", 100 }, { "CJE", 3e-10 }, { "CJC", 1.2e-10 } }),
        make ("2N3055", "NPN", { { "IS", 4.66e-12 }, { "BF", 90 }, { "BR", 2 }, { "VAF", 100 }, { "CJE", 5e-10 }, { "CJC", 3e-10 } }),
        make ("AC127", "NPN", { { "IS", 1.5e-6 }, { "BF", 85 }, { "BR", 18 }, { "VAF", 45 }, { "EG", 0.67 }, { "CJE", 1e-10 }, { "CJC", 7e-11 } }),
        make ("2SC945", "NPN", { { "IS", 3.51e-14 }, { "BF", 222 }, { "BR", 1 }, { "VAF", 315 }, { "CJE", 2e-11 }, { "CJC", 6.4e-12 } }),
        make ("2N1308", "NPN", { { "IS", 1.2e-6 }, { "BF", 140 }, { "BR", 15 }, { "VAF", 35 }, { "EG", 0.67 }, { "CJE", 2.5e-11 }, { "CJC", 1.5e-11 } }),
        make ("2SC2603", "NPN", { { "IS", 1.1e-14 }, { "BF", 350 }, { "BR", 6.5 }, { "VAF", 110 } }),
        make ("2SD1469", "NPN", { { "IS", 5e-14 }, { "BF", 260 }, { "BR", 50 }, { "VAF", 100 } }),      // almost as good upside down
        // transistors, PNP
        make ("2N3906", "PNP", { { "IS", 1.41e-15 }, { "BF", 180 }, { "BR", 4.98 }, { "VAF", 18.7 }, { "CJE", 8e-12 }, { "CJC", 9.7e-12 } }),
        make ("2N2907A", "PNP", { { "IS", 1e-14 }, { "BF", 200 }, { "BR", 3.6 }, { "VAF", 115 }, { "CJE", 2e-11 }, { "CJC", 1.5e-11 } }),
        make ("BC557B", "PNP", { { "IS", 2e-14 }, { "BF", 290 }, { "BR", 12 }, { "VAF", 40 }, { "CJE", 1.2e-11 }, { "CJC", 6e-12 } }),
        make ("2N5087", "PNP", { { "IS", 6.7e-15 }, { "BF", 350 }, { "BR", 4.7 }, { "VAF", 45 }, { "CJE", 6e-12 }, { "CJC", 4e-12 } }),
        make ("2SA733", "PNP", { { "IS", 5.59e-14 }, { "BF", 205 }, { "BR", 2.05 }, { "VAF", 135 }, { "CJE", 3.5e-11 }, { "CJC", 1.3e-11 } }),
        make ("2SA1115", "PNP", { { "IS", 1.2e-14 }, { "BF", 370 }, { "BR", 6 }, { "VAF", 90 } }),
        make ("BD140", "PNP", { { "IS", 1.5e-13 }, { "BF", 110 }, { "BR", 10 }, { "VAF", 80 }, { "CJE", 9e-11 }, { "CJC", 4e-11 } }),
        make ("AC128", "PNP", { { "IS", 1.8e-6 }, { "BF", 95 }, { "BR", 18 }, { "VAF", 45 }, { "EG", 0.67 }, { "CJE", 1e-10 }, { "CJC", 1e-10 } }),
        make ("OC44", "PNP", { { "IS", 2.029e-6 }, { "NF", 1.062 }, { "BF", 108.1 }, { "BR", 8.602 }, { "EG", 0.67 }, { "CJE", 4.1e-10 }, { "CJC", 1e-11 } }),
        make ("OC71", "PNP", { { "IS", 1.8e-6 }, { "BF", 47 }, { "BR", 10 }, { "VAF", 30 }, { "EG", 0.67 }, { "CJE", 1e-10 }, { "CJC", 4e-11 } }),
        make ("NKT275", "PNP", { { "IS", 2.4e-6 }, { "BF", 85 }, { "BR", 12 }, { "VAF", 35 }, { "EG", 0.67 }, { "CJE", 1e-10 }, { "CJC", 6e-11 } }),
        // diodes
        make ("1N4148", "D", { { "IS", 2.52e-9 }, { "N", 1.752 }, { "CJO", 4e-12 } }),
        make ("1SS133", "D", { { "IS", 1.45e-9 }, { "N", 1.71 } }),
        make ("1N4001", "D", { { "IS", 1.4e-8 }, { "N", 1.98 }, { "CJO", 2.6e-11 } }),
        make ("1N34A", "D", { { "IS", 2e-7 }, { "N", 1.3 }, { "EG", 0.67 } }),
        make ("OA91", "D", { { "IS", 1.2e-7 }, { "N", 1.55 }, { "EG", 0.67 } }),
        make ("1N5817", "D", { { "IS", 3.2e-6 }, { "N", 1.04 }, { "EG", 0.69 } }),
        make ("BAT41", "D", { { "IS", 2e-8 }, { "N", 1.15 }, { "EG", 0.69 }, { "CJO", 2e-12 } }),
        // the ones that light up, from the colour that opens first
        make ("INFRARED", "D", { { "IS", 3e-10 }, { "N", 2.6 }, { "EG", 1.42 }, { "LED", 4 } }),
        make ("RED", "D", { { "IS", 9.32e-11 }, { "N", 3.73 }, { "EG", 1.9 }, { "LED", 1 } }),
        make ("YELLOW", "D", { { "IS", 1.2e-13 }, { "N", 3.0 }, { "EG", 2.1 }, { "LED", 5 } }),
        make ("GREEN", "D", { { "IS", 2.2e-13 }, { "N", 3.4 }, { "EG", 2.2 }, { "LED", 2 } }),
        make ("BLUE", "D", { { "IS", 1e-15 }, { "N", 4.0 }, { "EG", 2.7 }, { "LED", 3 } }),
        make ("WHITE", "D", { { "IS", 6e-17 }, { "N", 3.9 }, { "EG", 2.7 }, { "LED", 6 } }),
        // the ones that give in backwards, at a voltage you can count on
        make ("ZENER3V3", "D", { { "IS", 1e-13 }, { "N", 1.1 }, { "BV", 3.3 }, { "NBV", 3 } }),
        make ("ZENER5V1", "D", { { "IS", 1e-13 }, { "N", 1.1 }, { "BV", 5.1 } }),
        make ("ZENER9V1", "D", { { "IS", 1e-13 }, { "N", 1.1 }, { "BV", 9.1 } }),
        make ("ZENER12V", "D", { { "IS", 1e-13 }, { "N", 1.1 }, { "BV", 12 } }),
        // valves
        make ("12AX7", "TRIODE", { { "MU", 100 }, { "EX", 1.4 }, { "KG1", 1060 }, { "KP", 600 }, { "KVB", 300 }, { "RGI", 2000 } }),
        make ("12AT7", "TRIODE", { { "MU", 60 }, { "EX", 1.35 }, { "KG1", 590 }, { "KP", 300 }, { "KVB", 300 }, { "RGI", 2000 } }),
        make ("12AY7", "TRIODE", { { "MU", 44.16 }, { "EX", 1.113 }, { "KG1", 1192 }, { "KP", 410 }, { "KVB", 300 }, { "RGI", 2000 } }),
        make ("12AU7", "TRIODE", { { "MU", 21.5 }, { "EX", 1.3 }, { "KG1", 1180 }, { "KP", 84 }, { "KVB", 300 }, { "RGI", 2000 } }),
        make ("6DJ8", "TRIODE", { { "MU", 28 }, { "EX", 1.3 }, { "KG1", 330 }, { "KP", 320 }, { "KVB", 300 }, { "RGI", 2000 } }),
        make ("6SL7", "TRIODE", { { "MU", 70 }, { "EX", 1.4 }, { "KG1", 1680 }, { "KP", 420 }, { "KVB", 300 }, { "RGI", 2000 } }),
        make ("6SN7", "TRIODE", { { "MU", 21 }, { "EX", 1.36 }, { "KG1", 1460 }, { "KP", 150 }, { "KVB", 400 }, { "RGI", 2000 } }),
        make ("300B", "TRIODE", { { "MU", 3.95 }, { "EX", 1.4 }, { "KG1", 1550 }, { "KP", 65 }, { "KVB", 300 }, { "RGI", 1000 } }),
        // field-effect transistors with a junction, N then P
        make ("J201", "NJF", { { "VTO", -0.8 }, { "BETA", 1.3e-3 }, { "LAMBDA", 2.25e-3 }, { "IS", 1e-14 } }),
        make ("2N5457", "NJF", { { "VTO", -1.4 }, { "BETA", 1.125e-3 }, { "LAMBDA", 2.3e-3 }, { "IS", 1e-14 } }),
        make ("2N5952", "NJF", { { "VTO", -2.2 }, { "BETA", 1.6e-3 }, { "LAMBDA", 4e-3 }, { "IS", 1e-14 } }),
        make ("2N3819", "NJF", { { "VTO", -3 }, { "BETA", 1.304e-3 }, { "LAMBDA", 2.25e-3 }, { "IS", 3.4e-14 } }),
        make ("MPF102", "NJF", { { "VTO", -3.2 }, { "BETA", 9e-4 }, { "LAMBDA", 3e-3 }, { "IS", 1e-14 } }),
        make ("BF245B", "NJF", { { "VTO", -2.3 }, { "BETA", 1.5e-3 }, { "LAMBDA", 5e-3 }, { "IS", 1e-14 } }),
        make ("2SK30A", "NJF", { { "VTO", -1.6 }, { "BETA", 6e-4 }, { "LAMBDA", 2e-3 }, { "IS", 1e-14 } }),
        make ("2SK170", "NJF", { { "VTO", -0.45 }, { "BETA", 3.3e-2 }, { "LAMBDA", 5e-3 }, { "IS", 2e-13 }, { "CGS", 2.5e-11 }, { "CGD", 2e-11 } }),
        make ("2N5460", "PJF", { { "VTO", -2.6 }, { "BETA", 5e-4 }, { "LAMBDA", 4e-3 }, { "IS", 1e-14 } }),
        make ("J175", "PJF", { { "VTO", -4 }, { "BETA", 1.9e-3 }, { "LAMBDA", 1e-2 }, { "IS", 1e-14 } }),
        // field-effect transistors with an insulated gate, N then P
        make ("2N7000", "NMOS", { { "VTO", 1.8 }, { "KP", 0.1 }, { "LAMBDA", 2e-3 } }),
        make ("CD4007N", "NMOS", { { "VTO", 1.4 }, { "KP", 6e-4 }, { "LAMBDA", 1e-2 } }),
        make ("IRF520", "NMOS", { { "VTO", 3.3 }, { "KP", 1.2 }, { "LAMBDA", 5e-3 }, { "CGS", 3e-10 }, { "CGD", 4e-11 } }),
        make ("4069N", "NMOS", { { "VTO", 1.15 }, { "KP", 1.4e-3 }, { "LAMBDA", 3e-2 } }),      // the two halves of an inverter
        make ("4069P", "PMOS", { { "VTO", -1.03 }, { "KP", 1.4e-3 }, { "LAMBDA", 3e-2 } }),
        make ("BS250", "PMOS", { { "VTO", -1.8 }, { "KP", 0.06 }, { "LAMBDA", 2e-3 } }),
        make ("CD4007P", "PMOS", { { "VTO", -1.6 }, { "KP", 5e-4 }, { "LAMBDA", 1e-2 } }),
        // op-amps. SLEW is how fast the output can move, in volts a second; the ones without it get anywhere within one step
        make ("TL072", "OPAMP", { { "GBW", 3e6 }, { "RO", 100 }, { "HEAD", 1.5 } }),
        make ("TL061", "OPAMP", { { "GBW", 1e6 }, { "RO", 200 }, { "HEAD", 1.5 }, { "SLEW", 3.5e6 } }),
        make ("LM741", "OPAMP", { { "GBW", 1e6 }, { "RO", 75 }, { "HEAD", 2.0 }, { "SLEW", 5e5 } }),
        make ("RC4558", "OPAMP", { { "GBW", 3e6 }, { "RO", 75 }, { "HEAD", 1.5 }, { "SLEW", 1.7e6 } }),
        make ("M5218", "OPAMP", { { "GBW", 7e6 }, { "RO", 75 }, { "HEAD", 1.0 }, { "SLEW", 2.2e6 } }),
        make ("LM358", "OPAMP", { { "GBW", 7e5 }, { "RO", 200 }, { "HEAD", 1.3 }, { "SLEW", 3e5 } }),
        make ("LM308", "OPAMP", { { "GBW", 1e6 }, { "RO", 100 }, { "HEAD", 1.0 }, { "SLEW", 3e5 } }),
        make ("OP07", "OPAMP", { { "GBW", 6e5 }, { "RO", 60 }, { "HEAD", 2.0 }, { "SLEW", 3e5 } }),
        make ("NE5532", "OPAMP", { { "GBW", 1e7 }, { "RO", 50 }, { "HEAD", 2.0 } }),
        make ("OPA2134", "OPAMP", { { "GBW", 8e6 }, { "RO", 30 }, { "HEAD", 1.0 } }),
        make ("LM339", "OPAMP", { { "GBW", 2e7 }, { "RO", 60 }, { "HEAD", 0.2 } }),      // a comparator. Its output can only pull down: put a diode behind it
        // amplifiers whose strength is a current: what flows into the bias pin, through N junctions, is the most that can come out.
        // The LM4250 is an op-amp with such a pin; its own small capacitor and its output stage have to be put next to it
        make ("LM13700", "OTA", { { "IS", 6e-15 }, { "N", 2 }, { "HEAD", 0.5 } }),
        make ("CA3080", "OTA", { { "IS", 3e-15 }, { "N", 1 }, { "HEAD", 0.6 } }),
        make ("LM4250", "OTA", { { "IS", 3e-15 }, { "N", 1 }, { "HEAD", 0.6 } }),
        // and one that compares currents. Both inputs are a junction; what goes into + is taken away from - by a mirror. IQ over C is how fast it can rise
        make ("VTL5C3", "OPTO", { { "IS", 1e-17 }, { "N", 2 }, { "R1", 3e4 }, { "SLOPE", 0.8 }, { "DARK", 1e7 }, { "RISE", 2.5e-3 }, { "FALL", 1e-2 }, { "LED", 6 } }),      // 30k at 1 mA, 5k at 10 mA
        make ("LM3900", "NORTON", { { "IS", 1e-14 }, { "BF", 80 }, { "IQ", 2e-6 }, { "C", 4e-12 }, { "GAIN", 2800 }, { "RO", 100 }, { "HEAD", 0.8 }, { "LOW", 0.1 } }),
    };
    return all;
}

// ------------------------------------------------------------------ the deck
int Deck::find (const std::string& name) const { const auto l = lower (name); if (l == "gnd") return 0; for (size_t i = 0; i < nodes.size(); ++i) if (nodes[i] == l) return (int) i; return -1; }
int Deck::node (const std::string& name) { const int i = find (name); if (i >= 0) return i; nodes.push_back (lower (name)); return (int) nodes.size() - 1; }
int Deck::part (const std::string& name) const { const auto l = lower (name); for (size_t i = 0; i < parts.size(); ++i) if (lower (parts[i].name) == l) return (int) i; return -1; }
void Deck::straighten()
{
    for (const auto& name : calm) if (const int i = part (name); i >= 0 && parts[(size_t) i].kind == 'U')      // + - vcc vee out becomes out 0 + -
    {
        auto& p = parts[(size_t) i]; const auto n = p.n; const auto* m = model (p.model); p.kind = 'E'; p.n = { n[0], 0, n[1], n[2] }; p.value = Expr (1e5); p.ro = m != nullptr ? m->get ("RO", 75) : 75; p.lim = 0; p.model.clear();
    }
}
const Model* Deck::model (const std::string& name) const
{
    const auto i = models.find (upper (name)); if (i != models.end()) return &i->second;
    for (const auto& m : bin()) if (m.name == upper (name)) return &m; return nullptr;
}

Deck read (const std::string& text)
{
    Deck d; std::vector<Line> lines; std::map<std::string, Sub> subs;
    const auto wrong = [&] (int no, std::string s) { if (d.errors.size() < 40) d.errors.push_back ({ no, std::move (s) }); };
    {   // lines: comments off, "+" joined to the one before, subcircuits put aside
        std::istringstream in (text); std::string s; int no = 0; bool titled = false; Sub* open = nullptr; std::string openName;
        while (std::getline (in, s))
        {
            ++no; while (! s.empty() && (s.back() == '\r' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
            size_t a = 0; while (a < s.size() && std::isspace ((unsigned char) s[a])) ++a; s = s.substr (a);
            if (! titled) { if (s.empty()) continue; d.title = s[0] == '*' ? s.substr (std::min (s.size(), s.find_first_not_of ("* "))) : s; titled = true; continue; }
            if (s.empty()) continue;
            if (s[0] == '*') { if (s.size() > 2 && s[1] == '@') lines.push_back ({ no, "", s.substr (2) }); continue; }
            std::string note; if (const auto c = s.find (';'); c != std::string::npos) { note = s.substr (c + 1); s = s.substr (0, c); }
            auto& target = open != nullptr ? open->lines : lines;
            if (s[0] == '+') { if (target.empty()) wrong (no, "a line that starts with + goes on from the one before, and there is none"); else target.back().text += " " + s.substr (1); continue; }
            const auto l = lower (s);
            if (l.rfind (".subckt", 0) == 0) { const auto w = words (s); if (w.size() < 3) { wrong (no, ".subckt needs a name and its nodes"); continue; } openName = lower (w[1]); open = &subs[openName]; for (size_t i = 2; i < w.size() && w[i].find ('=') == std::string::npos && lower (w[i]) != "params:"; ++i) open->ports.push_back (lower (w[i])); continue; }
            if (l.rfind (".ends", 0) == 0) { if (open == nullptr) wrong (no, ".ends without a .subckt"); open = nullptr; continue; }
            if (l == ".end") break;
            target.push_back ({ no, s, note });
        }
        if (open != nullptr) wrong (no, "the .subckt \"" + openName + "\" has no .ends");
    }

    // models and parameters first: a part may come before what it refers to
    const auto early = [&] (const std::vector<Line>& ls)
    {
        for (const auto& l : ls)
        {
            const auto w = words (l.text); if (w.empty()) continue; const auto k = lower (w[0]);
            if (k == ".model")
            {
                if (w.size() < 3) { wrong (l.no, ".model needs a name and a kind"); continue; }
                Model m; m.name = upper (w[1]); m.type = upper (w[2]);
                static const char* const kinds[] = { "D", "NPN", "PNP", "NJF", "PJF", "NMOS", "PMOS", "TRIODE", "OPAMP", "OTA", "NORTON" };
                if (std::none_of (std::begin (kinds), std::end (kinds), [&] (const char* t) { return m.type == t; })) { wrong (l.no, "I don't have parts of the kind " + m.type); continue; }
                for (size_t i = 3; i < w.size(); ++i) { const auto e = w[i].find ('='); double x = 0; if (e == std::string::npos) continue; if (number (w[i].substr (e + 1), x)) m.p[upper (w[i].substr (0, e))] = x; else if (e + 1 < w[i].size() && digit (w[i][e + 1])) d.notes.push_back ({ l.no, "I can't read " + w[i] + ", so it is left out" }); }
                d.models[m.name] = m;
            }
            else if (k == ".param") for (size_t i = 1; i < w.size(); ++i) { const auto e = w[i].find ('='); if (e == std::string::npos) { wrong (l.no, ".param needs name=value"); continue; } try { d.params[lower (w[i].substr (0, e))] = value (w[i].substr (e + 1), d.params); } catch (const std::string& s) { wrong (l.no, s); } }
        }
    };
    early (lines); for (const auto& [name, s] : subs) early (s.lines);

    std::string tapName; int tapLine = 0;
    std::function<void (const std::vector<Line>&, const std::string&, const std::map<std::string, std::string>&, int)> put;
    put = [&] (const std::vector<Line>& ls, const std::string& prefix, const std::map<std::string, std::string>& ports, int depth)
    {
        const auto nodeOf = [&] (const std::string& w) { const auto l = lower (w); if (l == "0" || l == "gnd") return 0; const auto p = ports.find (l); return d.node (p != ports.end() ? p->second : prefix + l); };
        for (const auto& l : ls)
        {
            if (l.text.empty())      // *@ joint a1 4 7
            {
                In in (l.note); std::string what, node; float x, y; in >> what >> node >> x >> y; if (in && what == "joint") if (const int n = d.find (prefix + node); n >= 0) d.joints.push_back ({ n, x, y });
                continue;
            }
            auto w = words (l.text); if (w.empty()) continue; const auto k = lower (w[0]);
            if (k[0] == '.')
            {
                try
                {
                    if (k == ".out") { if (w.size() < 3) throw std::string (".out needs two nodes: .out p n 1"); d.outP = nodeOf (w[1]); d.outN = nodeOf (w[2]); d.outGain = 1; if (w.size() > 3) { const auto g = value (w[3], d.params); if (! g.plain()) throw std::string (".out can't follow a knob: give it a plain number, and put the knob in a part"); d.outGain = g.code[0].x; } }
                    else if (k == ".sense") { if (w.size() < 3) throw std::string (".sense needs A, B or CUT and a node"); const auto t = lower (w[1]); (t == "a" ? d.senseA : t == "b" ? d.senseB : d.senseCut) = nodeOf (w[2]); }
                    else if (k == ".send") { if (w.size() < 2) throw std::string (".send needs a node"); d.sendFrom = nodeOf (w[1]); }
                    else if (k == ".calm") for (size_t i = 1; i < w.size(); ++i) d.calm.push_back (prefix + w[i]);
                    else if (k == ".flip") for (size_t i = 1; i < w.size(); ++i) d.flips.push_back (prefix + w[i]);
                    else if (k == ".tap") { if (w.size() < 2) throw std::string (".tap needs the name of an E or G part"); tapName = prefix + w[1]; tapLine = l.no; }
                    else if (k == ".knob") { const auto rest = l.text.substr (5); const auto a = rest.find ('"'), b = rest.find ('"', a + 1); if (a == std::string::npos || b == std::string::npos) throw std::string (".knob needs a name in \"quotes\""); const auto which = words (rest.substr (0, a)); auto& knob = d.knob[which.empty() ? (int) vShape : knobOf (which[0])]; knob.name = rest.substr (a + 1, b - a - 1); knob.tip = rest.substr (std::min (rest.size(), rest.find_first_not_of (' ', b + 1))); }
                    else if (k == ".percent") d.percent = true;
                    else if (k == ".ours") for (size_t i = 1; i < w.size(); ++i) d.knob[knobOf (w[i])].ours = true;
                    else if (k == ".clock") { double x; if (w.size() < 2 || ! number (w[1], x) || x <= 0) throw std::string (".clock needs a frequency"); d.clock = x; if (w.size() > 2) { if (! number (w[2], x) || x < 1e-7) throw std::string (".clock's second number is the longest step it may take, in seconds"); d.longest = x; } }
                    else if (k == ".strike") { double x; if (w.size() < 2 || ! number (w[1], x) || x < 1e-5 || x > 0.1) throw std::string (".strike needs a time, from 10u to 100m"); d.strike = x; if (w.size() > 2) { double many, apart; if (w.size() < 4 || ! number (w[2], many) || ! number (w[3], apart) || many < 1 || many > 8 || apart < x || apart > 0.1) throw std::string ("after the time, .strike needs how many times (1 to 8) and how far apart (up to 100m)"); d.strikes = (int) many; d.apart = apart; } }
                    else if (k == ".warm") { double x; if (w.size() < 2 || ! number (w[1], x) || x < 0 || x > 3) throw std::string (".warm needs a time in seconds, up to 3"); d.warm = x; }
                    else if (k == ".metal") { if (w.size() < 7) throw std::string (".metal needs six frequencies"); for (size_t i = 0; i < 6; ++i) { double x; if (! number (w[i + 1], x) || x < 10 || x > 20000) throw std::string (".metal needs six frequencies, from 10 to 20k"); d.metal[i] = x; } }
                    else if (k == ".tune") { double a, b; if (w.size() < 3 || ! number (w[1], a) || ! number (w[2], b) || a <= 0 || b <= a) throw std::string (".tune needs the smallest and the largest current"); d.tuneLo = a; d.tuneHi = b; d.tuneEven = w.size() > 3 && w[3] == "even"; d.tuneFine = w.size() > 3 && w[3] == "fine"; }
                    else if ((k == ".options" || k == ".option") && w.size() > 1 && w[1].rfind ("vntol=", 0) == 0)
                    {
                        double x; if (! number (w[1].substr (6), x) || x <= 0) throw std::string ("vntol needs a voltage"); d.vntol = std::clamp (x, 1e-9, 0.1);
                        for (size_t q = 2; q < w.size(); ++q) if (w[q].rfind ("predict=", 0) == 0 && number (w[q].substr (8), x)) d.predict = std::clamp (x, 0.0, 1.0);
                    }
                    else if (k != ".model" && k != ".param") d.notes.push_back ({ l.no, k + " is left out: this one only ever plays in time" });
                }
                catch (const std::string& s) { wrong (l.no, s); }
                continue;
            }
            Part p; p.line = l.no; p.name = prefix + w[0]; p.kind = (char) std::toupper ((unsigned char) w[0][0]);
            {   // ;@ x y turn
                In in (l.note); std::string at; if (in >> at && at == "@") { in >> p.x >> p.y; if (! (in >> p.turn)) p.turn = 0; }
            }
            try
            {
                if (d.part (p.name) >= 0) throw std::string ("there are two parts called " + p.name);
                const auto need = [&] (size_t n, const char* how) { if (w.size() < n) throw std::string (w[0] + " needs " + how); };
                const auto option = [&] (const char* key, double other) { for (const auto& x : w) if (x.rfind (std::string (key) + "=", 0) == 0) { double v; if (number (x.substr (std::string (key).size() + 1), v)) return v; } return other; };
                switch (p.kind)
                {
                    case 'R': case 'C': case 'L':
                        need (4, "two nodes and a value"); p.n = { nodeOf (w[1]), nodeOf (w[2]) }; p.value = value (w[3], d.params);
                        if (p.value.plain() && p.value.code[0].x <= 0) throw std::string (w[0] + " needs a value above zero"); break;
                    case 'V': case 'I':
                    {
                        need (4, "two nodes and a value"); p.n = { nodeOf (w[1]), nodeOf (w[2]) }; size_t i = 3; p.value = Expr (0.0);
                        for (const auto& [name, s] : kSignals) if (upper (w[i]) == name) { p.sig = s; p.value = Expr (1.0); ++i; break; }
                        if (p.sig == sOne && upper (w[i]) == "DC") ++i;
                        if (i < w.size())
                        {
                            const auto u = upper (w[i]);
                            if (p.sig == sOne && (u == "SIN" || u == "PULSE" || u == "AC" || u == "PWL" || u == "EXP"))      // somebody's test signal: the synth's own takes its place
                            {
                                double a = 1, x; if (u == "AC") { if (i + 1 < w.size() && number (w[i + 1], x)) a = x; } else if (u == "SIN" && i + 2 < w.size() && number (w[i + 2], x)) a = x; else if (u == "PULSE" && i + 2 < w.size() && number (w[i + 2], x)) a = x;
                                p.sig = sIn; p.value = Expr (a); d.notes.push_back ({ l.no, w[0] + " was a test signal, so the oscillators go in there" });
                            }
                            else p.value = value (w[i], d.params);
                        }
                        break;
                    }
                    case 'E': case 'G':
                        need (6, "two nodes out, two nodes in and a gain"); p.n = { nodeOf (w[1]), nodeOf (w[2]), nodeOf (w[3]), nodeOf (w[4]) }; p.value = value (w[5], d.params); for (const auto& x : w) if (x.rfind ("lim=", 0) == 0 || x.rfind ("ro=", 0) == 0) { double plain; if (! number (x.substr (x.find ('=') + 1), plain)) throw std::string (w[0] + ": LIM and RO have to be plain numbers"); } p.lim = option ("lim", 0); p.ro = option ("ro", p.kind == 'E' ? 1.0 : 0.0); if (p.ro < 0.01 && p.kind == 'E') p.ro = 0.01; break;
                    case 'S': { need (5, "two nodes, the node that says where the arm is, and where this contact is"); p.n = { nodeOf (w[1]), nodeOf (w[2]), nodeOf (w[3]) }; p.value = value (w[4], d.params); p.ro = option ("ro", 1e6); if (p.ro < 1) p.ro = 1; break; }
                    case 'D': need (4, "two nodes and a model"); p.n = { nodeOf (w[1]), nodeOf (w[2]) }; p.model = upper (w[3]); break;
                    case 'Q': { need (5, "collector, base, emitter and a model"); p.n = { nodeOf (w[1]), nodeOf (w[2]), nodeOf (w[3]) }; size_t m = 4; if (w.size() > 5 && d.model (w[4]) == nullptr && d.model (w[5]) != nullptr) m = 5; p.model = upper (w[m]); break; }
                    case 'J': need (5, "drain, gate, source and a model"); p.n = { nodeOf (w[1]), nodeOf (w[2]), nodeOf (w[3]) }; p.model = upper (w[4]); break;
                    case 'M': { need (5, "drain, gate, source and a model"); p.n = { nodeOf (w[1]), nodeOf (w[2]), nodeOf (w[3]) }; p.model = upper (w[w.size() > 5 && w[5].find ('=') == std::string::npos ? 5 : 4]); break; }
                    case 'X':
                    {
                        while (w.size() > 1 && (w.back().find ('=') != std::string::npos)) w.pop_back(); need (3, "nodes and the name of a part");
                        const auto name = lower (w.back()); const auto s = subs.find (name);
                        if (s != subs.end())
                        {
                            if (depth > 8) throw std::string ("subcircuits inside each other, without end"); if (w.size() - 2 != s->second.ports.size()) throw std::string (w[0] + ": " + name + " has " + std::to_string (s->second.ports.size()) + " nodes, not " + std::to_string (w.size() - 2));
                            std::map<std::string, std::string> inner; for (size_t i = 0; i < s->second.ports.size(); ++i) inner[s->second.ports[i]] = d.nodes[(size_t) nodeOf (w[i + 1])]; put (s->second.lines, prefix + lower (w[0]) + ".", inner, depth + 1); continue;
                        }
                        const auto* m = d.model (name); if (m == nullptr) throw std::string ("there is no part or subcircuit called " + w.back());
                        p.model = m->name;
                        if (m->type == "TRIODE") { need (5, "plate, grid, cathode and a valve"); p.kind = 'T'; p.n = { nodeOf (w[1]), nodeOf (w[2]), nodeOf (w[3]) }; }
                        else if (m->type == "OPAMP") { need (7, "in+, in-, supply+, supply-, out and an op-amp"); p.kind = 'U'; p.n = { nodeOf (w[5]), nodeOf (w[1]), nodeOf (w[2]), nodeOf (w[3]), nodeOf (w[4]) }; }
                        else if (m->type == "OTA") { need (8, "in+, in-, bias, supply+, supply-, out and an OTA"); p.kind = 'O'; p.n = { nodeOf (w[6]), nodeOf (w[1]), nodeOf (w[2]), nodeOf (w[3]), nodeOf (w[5]), nodeOf (w[4]) }; }
                        else if (m->type == "NORTON") { need (7, "in+, in-, supply+, supply-, out and a Norton amplifier"); p.kind = 'N'; p.n = { nodeOf (w[5]), nodeOf (w[1]), nodeOf (w[2]), nodeOf (w[4]), nodeOf (w[3]) }; }
                        else if (m->type == "OPTO") { need (6, "two nodes for the lamp, two for the resistor and a vactrol"); p.kind = 'H'; p.n = { nodeOf (w[1]), nodeOf (w[2]), nodeOf (w[3]), nodeOf (w[4]) }; }
                        else throw std::string (w.back() + " isn't a valve or an amplifier; those are the X parts that need no .subckt"); break;
                    }
                    default: throw std::string ("I don't have parts that start with " + std::string (1, p.kind) + ". There are R C L D Q J M S V I E G and X");
                }
                if (! p.model.empty())
                {
                    const auto* m = d.model (p.model); if (m == nullptr) throw std::string ("there is no .model " + p.model + ", and it isn't in the parts bin");
                    const auto& t = m->type; const bool fits = p.kind == 'D' ? t == "D" : p.kind == 'Q' ? t == "NPN" || t == "PNP" : p.kind == 'J' ? t == "NJF" || t == "PJF" : p.kind == 'M' ? t == "NMOS" || t == "PMOS" : true;
                    if (! fits) throw std::string (p.model + " can't be " + w[0] + ": it is a " + t);
                }
                d.parts.push_back (std::move (p)); if (d.parts.size() > 400) { wrong (l.no, "that is more than 400 parts"); return; }
            }
            catch (const std::string& s) { wrong (l.no, s); }
        }
    };
    put (lines, "", {}, 0);
    if (! tapName.empty()) { d.tapFrom = d.part (tapName); if (d.tapFrom < 0 || (d.parts[(size_t) d.tapFrom].kind != 'E' && d.parts[(size_t) d.tapFrom].kind != 'G')) { wrong (tapLine, ".tap: there is no E or G part called " + tapName); d.tapFrom = -1; } }
    if (d.tuneHi <= 0 && std::any_of (d.parts.begin(), d.parts.end(), [] (const Part& p) { return p.sig == sCut; })) { d.tuneLo = 5e-8; d.tuneHi = 2e-3; d.notes.push_back ({ 0, "no .tune, so CUT goes from 0.05u to 2m" }); }
    if (d.outP < 0) { const int o = d.find ("out"); if (o > 0) { d.outP = o; d.notes.push_back ({ 0, "no .out, so what you hear is the node called out" }); } else wrong (0, "nothing says where the sound comes out: add a line like .out out 0 1"); }
    if (d.parts.empty()) wrong (0, "there are no parts in it");
    return d;
}

// ------------------------------------------------------------------ what was done by hand
Edits Edits::from (const std::string& text) { Edits e; std::istringstream in (text); std::string s; while (std::getline (in, s)) { while (! s.empty() && std::isspace ((unsigned char) s.back())) s.pop_back(); if (! s.empty()) e.lines.push_back (s); } return e; }
std::string Edits::text() const { std::string s; for (const auto& l : lines) s += l + "\n"; return s; }
static bool starts (const std::string& line, const std::string& verb, const std::string& subject) { const auto w = words (line); return w.size() >= 2 && w[0] == verb && lower (w[1]) == lower (subject); }
void Edits::put (const std::string& verb, const std::string& subject, const std::string& rest) { const auto l = verb + " " + subject + (rest.empty() ? "" : " " + rest); for (auto& x : lines) if (starts (x, verb, subject)) { x = l; return; } lines.push_back (l); }
bool Edits::drop (const std::string& verb, const std::string& subject) { const auto n = lines.size(); lines.erase (std::remove_if (lines.begin(), lines.end(), [&] (const std::string& l) { return starts (l, verb, subject); }), lines.end()); return lines.size() != n; }
std::string Edits::get (const std::string& verb, const std::string& subject) const { for (const auto& l : lines) if (starts (l, verb, subject)) { const auto w = words (l); std::string s; for (size_t i = 2; i < w.size(); ++i) s += (i > 2 ? " " : "") + w[i]; return s; } return {}; }

void Edits::apply (Deck& d) const
{
    for (const auto& l : lines)
    {
        const auto w = words (l); if (w.size() < 2) continue;
        const int at = d.part (w[1]);
        if (w[0] == "set" && at >= 0 && w.size() > 2) { double x; if (number (w[2], x) && x > 0) d.parts[(size_t) at].scale = std::clamp (x, 1e-4, 1e4); }
        else if (w[0] == "swap" && at >= 0 && w.size() > 2)
        {
            const auto* now = d.model (d.parts[(size_t) at].model); const auto* m = d.model (w[2]); if (now == nullptr || m == nullptr) continue;
            const auto family = [] (const std::string& t) { return t == "PNP" ? std::string ("NPN") : t == "PJF" ? std::string ("NJF") : t == "PMOS" ? std::string ("NMOS") : t; };
            if (family (now->type) == family (m->type)) d.parts[(size_t) at].model = m->name;
        }
        else if (w[0] == "cut" && at >= 0) { d.parts.erase (d.parts.begin() + at); if (d.tapFrom == at) d.tapFrom = -1; else if (d.tapFrom > at) --d.tapFrom; }
        else if (w[0] == "tap" && w.size() > 2 && d.tapFrom >= 0) { const int a = d.find (w[1]), b = d.find (w[2]); if (a >= 0 && b >= 0) { auto& p = d.parts[(size_t) d.tapFrom]; p.n[2] = a; p.n[3] = b; } }
        else if (w[0] == "bend" && w.size() > 5)      // bend 1 R out cva 10k
        {
            const int slot = std::atoi (w[1].c_str()), a = d.find (w[3]), b = d.find (w[4]); if (slot < 1 || slot > 4 || a < 0 || b < 0 || a == b) continue;
            Part p; p.kind = (char) std::toupper ((unsigned char) w[2][0]); p.name = std::string (1, p.kind) + "bend" + std::to_string (slot); p.n = { a, b }; p.bend = slot;
            if (d.part (p.name) >= 0) continue;
            if (p.kind == 'D') { const auto* m = d.model (w[5]); if (m == nullptr || m->type != "D") continue; p.model = m->name; }
            else if (p.kind == 'R' || p.kind == 'C') { double x; if (! number (w[5], x) || x <= 0) continue; p.value = Expr (x); }
            else continue;
            d.parts.push_back (p);
        }
    }
    // a "set" may come before the bend it belongs to
    for (const auto& l : lines) { const auto w = words (l); if (w.size() > 2 && w[0] == "set") if (const int at = d.part (w[1]); at >= 0) { double x; if (number (w[2], x) && x > 0) d.parts[(size_t) at].scale = std::clamp (x, 1e-4, 1e4); } }
}
} // namespace spice
