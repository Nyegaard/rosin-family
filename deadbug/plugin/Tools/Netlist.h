// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
// A circuit, part for part, the way ngspice wants it: for the checks of the solver. The joints are called n1, n2 and so on, by their number in the deck
#include "../../../spice/Board.h"
#include <functional>
#include <map>
#include <sstream>
#include <string>
namespace nets
{
using namespace spice;
inline std::string str (double x) { char b[40]; std::snprintf (b, sizeof b, "%.12g", x); return b; }
inline std::string node (int i) { return i == 0 ? std::string ("0") : "n" + std::to_string (i); }
// charge: with the junctions' own capacitance, which the plugins leave out below 20 pF. source: what a source with a signal gives, as an expression
inline void parts (std::ostream& o, const Deck& d, const V* vars, bool charge, const std::function<std::string (const Part&, double)>& source)
{
    const auto n = [] (int i) { return node (i); }; std::map<std::string, bool> models; int id = 0;
    const auto extra = [&] (const std::string& a, const std::string& b, double f) { if (f >= 2e-11) o << "Cx" << ++id << " " << a << " " << b << " " << str (f) << "\n"; };
    for (const auto& p : d.parts)
    {
        const double x = p.value.at (vars) * p.scale; const std::string i = std::to_string (++id), a = n (p.n[0]), b = n (p.n[1]); const auto q = [&] (size_t k) { return n (p.n[k]); }; const Model* m = p.model.empty() ? nullptr : d.model (p.model);
        const auto signal = [&] { return source (p, x); };
        switch (p.kind)
        {
            case 'R': o << "R" << i << " " << a << " " << b << " " << str (std::max (x, 1e-3)) << "\n"; break;
            case 'C': o << "C" << i << " " << a << " " << b << " " << str (x) << "\n"; break;
            case 'L': o << "L" << i << " " << a << " " << b << " " << str (x) << "\n"; break;
            case 'V': if (signal().find_first_of ("(*") == std::string::npos) o << "V" << i << " " << a << " " << b << " " << signal() << "\n"; else o << "B" << i << " " << a << " " << b << " V=" << signal() << "\n"; break;
            case 'I': if (signal().find_first_of ("(*") == std::string::npos) o << "I" << i << " " << a << " " << b << " " << signal() << "\n"; else o << "B" << i << " " << a << " " << b << " I=" << signal() << "\n"; break;
            case 'E': o << "B" << i << " y" << i << " " << b << " V="; if (p.lim > 0) o << str (p.lim) << "*tanh(" << str (x / p.lim) << "*(v(" << q (2) << ")-v(" << q (3) << ")))\n"; else o << str (x) << "*(v(" << q (2) << ")-v(" << q (3) << "))\n"; o << "R" << i << " y" << i << " " << a << " " << str (p.ro) << "\n"; break;
            case 'G': o << "B" << i << " " << a << " " << b << " I="; if (p.lim > 0) o << str (p.lim) << "*tanh(" << str (x / p.lim) << "*(v(" << q (2) << ")-v(" << q (3) << ")))\n"; else o << str (x) << "*(v(" << q (2) << ")-v(" << q (3) << "))\n"; break;
            case 'D': case 'Q': case 'J': case 'M':
            {
                const std::string name = "M" + std::to_string ((int) std::hash<std::string>{} (p.model) & 0xffffff); if (! models[name]) { models[name] = true; o << ".model " << name << " " << m->type << "("; for (auto& [k, y] : m->p) if (k != "LED" && (charge || k[0] != 'C')) o << k << "=" << str (y) << " "; o << (p.kind == 'M' ? "LEVEL=1" : "") << ")\n"; }
                o << p.kind << i; const size_t pins = p.kind == 'D' ? 2 : p.kind == 'M' ? 4 : 3; for (size_t k = 0; k < pins; ++k) o << " " << (k < p.n.size() ? q (k) : q (2)); o << " " << name << (p.kind == 'M' ? " W=" + str (m->get ("W", 1) * 1e-4) + " L=" + str (m->get ("L", 1) * 1e-4) : "") << "\n";
                if (! charge) { if (p.kind == 'Q') { extra (q (1), q (2), m->get ("CJE", 0)); extra (q (1), a, m->get ("CJC", 0)); } else if (p.kind == 'D') extra (a, b, m->get ("CJO", 0)); else { extra (q (1), q (2), m->get ("CGS", 0)); extra (q (1), a, m->get ("CGD", 0)); } } break;
            }
            case 'T':
            {
                const double mu = m->get ("MU", 100), ex = m->get ("EX", 1.4), kg = m->get ("KG1", 1060), kp = m->get ("KP", 600), kvb = m->get ("KVB", 300), rgi = m->get ("RGI", 2000); const std::string k = q (2);
                o << "Be" << i << " e" << i << " 0 V=max(v(" << a << ")-v(" << k << "),0.01)\nBu" << i << " u" << i << " 0 V=" << str (kp) << "*(" << str (1 / mu) << "+(v(" << b << ")-v(" << k << "))/sqrt(" << str (kvb) << "+v(e" << i << ")*v(e" << i << ")))\n";
                o << "Bs" << i << " s" << i << " 0 V=v(u" << i << ")>30 ? v(u" << i << ") : ln(1+exp(max(v(u" << i << "),-60)))\nBp" << i << " " << a << " " << k << " I=" << str (2 / kg) << "*pow(max(v(e" << i << ")/" << str (kp) << "*v(s" << i << "),1e-30)," << str (ex) << ")\n";
                o << "Bg" << i << " " << b << " " << k << " I=" << str (0.1 / rgi) << "*((v(" << b << ")-v(" << k << "))>3 ? 10*(v(" << b << ")-v(" << k << ")) : ln(1+exp(10*max(v(" << b << ")-v(" << k << "),-6))))\n"; break;
            }
            case 'U':
            {   // one pole, then the rails, then its own resistance; the pole stops a little beyond the rails
                const double w = 6.283185307 * m->get ("GBW", 3e6), head = m->get ("HEAD", 1.5), slew = m->get ("SLEW", 0); const std::string diff = "(v(" + b + ")-v(" + q (2) + "))", mid = "((v(" + q (3) + ")+v(" + q (4) + "))/2)", sw = "((v(" + q (3) + ")-v(" + q (4) + "))/2-" + str (head) + ")";
                o << "Bx" << i << " 0 x" << i << " I=" << (slew > 0 ? str (slew * 1e-6) + "*tanh(" + diff + "*" + str (w / slew) + ")" : str (w * 1e-6) + "*" + diff) << "\nCx" << i << "o x" << i << " 0 1u\nBl" << i << " x" << i << " 0 I=1e3*(max(v(x" << i << ")-" << mid << "-4*" << sw << ",0)+min(v(x" << i << ")-" << mid << "+4*" << sw << ",0))\n";
                o << "By" << i << " y" << i << " 0 V=" << mid << "+" << sw << "*tanh((v(x" << i << ")-" << mid << ")/" << sw << ")\nRy" << i << " y" << i << " " << a << " " << str (m->get ("RO", 100)) << "\n"; break;
            }
            case 'O':
            {   // two exponentials in the bias pin, a tanh between the inputs, and each half gives in at its own supply
                const double vt = 8.617333262e-5 * 300.15, is = m->get ("IS", 6e-15), nj = m->get ("N", 2), head = m->get ("HEAD", 0.5); const std::string t = "tanh((v(" + b + ")-v(" + q (2) + "))*" + str (0.5 / vt) + ")";
                const auto half = [&] (const std::string& x) { return "(" + x + ">0 ? tanh(5*" + x + ") : 5*" + x + ")"; }; const std::string up = "(v(" + q (5) + ")-" + str (head) + "-v(" + a + "))", down = "(v(" + a + ")-v(" + q (4) + ")-" + str (head) + ")";
                o << "Db" << i << " " << q (3) << " eb" << i << " OB" << i << "\nVb" << i << " eb" << i << " " << q (4) << " 0\n.model OB" << i << " D(IS=" << str (is) << " N=" << str (nj) << ")\n";
                o << "Bo" << i << " 0 " << a << " I=i(Vb" << i << ")*((0.5+0.5*" << t << ")*" << half (up) << "-(0.5-0.5*" << t << ")*" << half (down) << ")\n"; break;
            }
            case 'N':
            {   // a diode and its mirror at +, a base at -, a current source into a capacitor, the rails
                const double vt = 8.617333262e-5 * 300.15, is = m->get ("IS", 1e-14), bf = m->get ("BF", 80), iq = m->get ("IQ", 2e-6), cc = m->get ("C", 4e-12); const std::string e = q (4 - 1), vn = "(v(" + q (2) + ")-v(" + e + "))", hi = "(v(" + q (4) + ")-" + str (m->get ("HEAD", 0.8)) + ")", lo = "(v(" + e + ")+" + str (m->get ("LOW", 0.1)) + ")", mid = "((" + hi + "+" + lo + ")/2)", sw = "((" + hi + "-" + lo + ")/2)";
                o << "Dp" << i << " " << b << " ep" << i << " NP" << i << "\nVp" << i << " ep" << i << " " << e << " 0\n.model NP" << i << " D(IS=" << str (is) << ")\nBm" << i << " " << q (2) << " " << e << " I=(i(Vp" << i << ")+" << str (is) << ")*max(1-exp(max(" << vn << ",-0.2)*" << str (-1 / vt) << "),-1)\n";
                o << "Dn" << i << " " << q (2) << " en" << i << " NN" << i << "\nVn" << i << " en" << i << " " << e << " 0\n.model NN" << i << " D(IS=" << str (is / bf) << ")\nBx" << i << " 0 x" << i << " I=" << str (iq) << "-" << str (bf) << "*i(Vn" << i << ")-" << str (iq / vt / m->get ("GAIN", 2800)) << "*(v(x" << i << ")-" << mid << ")\nCx" << i << "o x" << i << " 0 " << str (cc) << "\n";
                o << "Bl" << i << " x" << i << " 0 I=1e-1*(max(v(x" << i << ")-" << mid << "-4*" << sw << ",0)+min(v(x" << i << ")-" << mid << "+4*" << sw << ",0))\nBy" << i << " y" << i << " 0 V=" << mid << "+" << sw << "*tanh((v(x" << i << ")-" << mid << ")/" << sw << ")\nRy" << i << " y" << i << " " << a << " " << str (m->get ("RO", 100)) << "\n"; break;
            }
            case 'H':
            {   // a diode that is looked at, what it says with a delay (in mA), and a conductance made of that
                const std::string now = "max(i(Vh" + i + ")*1e3,0)", lit = "v(lt" + i + ")";
                o << "Dh" << i << " " << a << " eh" << i << " HL" << i << "\nVh" << i << " eh" << i << " " << b << " 0\n.model HL" << i << " D(IS=" << str (m->get ("IS", 1e-17)) << " N=" << str (m->get ("N", 2)) << ")\n";
                o << "Bt" << i << " 0 lt" << i << " I=(" << now << "-" << lit << ")*(" << now << ">" << lit << " ? " << str (1e-6 / m->get ("RISE", 2.5e-3)) << " : " << str (1e-6 / m->get ("FALL", 1e-2)) << ")\nCt" << i << "o lt" << i << " 0 1u\n";
                o << "Br" << i << " " << q (2) << " " << q (3) << " I=(v(" << q (2) << ")-v(" << q (3) << "))*(" << str (1 / m->get ("R1", 3e4)) << "*pow(max(" << lit << ",1e-9)," << str (m->get ("SLOPE", 0.8)) << ")+" << str (1 / m->get ("DARK", 1e7)) << ")\n"; break;
            }
            case 'S': o << "Bs" << i << " " << a << " " << b << " I=(v(" << a << ")-v(" << b << "))*" << str (1 / p.ro) << "*max(1-abs(v(" << q (2) << ")-" << str (x) << "),0)\n"; break;
            default: std::printf ("no idea what %c is\n", p.kind);
        }
    }
}
} // namespace nets
