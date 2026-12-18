// DSP sin dependencias de JUCE: perfil de audífonos, simulación de ambientes y mono.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

namespace hc {

constexpr double kPi = 3.14159265358979323846;
constexpr int kMaxFilters = 32;

inline float dbToGain(float db) { return std::pow(10.0f, db / 20.0f); }

enum class Type { None, Peak, LowShelf, HighShelf, HighPass, LowPass };

struct Filter { Type type = Type::None; float fc = 1000, gainDb = 0, q = 0.7071f; };

// Biquad RBJ, forma directa II transpuesta.
struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void set(const Filter& f, double sr, float amount = 1.0f) {
        if (f.type == Type::None) { b0 = 1; b1 = b2 = a1 = a2 = 0; return; }
        const double fc = std::clamp((double) f.fc, 10.0, sr * 0.45);
        const double w = 2 * kPi * fc / sr, c = std::cos(w);
        const double al = std::sin(w) / (2 * std::max(0.1, (double) f.q));
        const double A = std::pow(10.0, f.gainDb * amount / 40.0);
        const double s = 2 * std::sqrt(A) * al;
        double B0, B1, B2, A0, A1, A2;
        switch (f.type) {
            case Type::Peak:
                B0 = 1 + al * A; B1 = -2 * c; B2 = 1 - al * A;
                A0 = 1 + al / A; A1 = -2 * c; A2 = 1 - al / A; break;
            case Type::LowShelf:
                B0 = A * ((A + 1) - (A - 1) * c + s); B1 = 2 * A * ((A - 1) - (A + 1) * c);
                B2 = A * ((A + 1) - (A - 1) * c - s); A0 = (A + 1) + (A - 1) * c + s;
                A1 = -2 * ((A - 1) + (A + 1) * c);    A2 = (A + 1) + (A - 1) * c - s; break;
            case Type::HighShelf:
                B0 = A * ((A + 1) + (A - 1) * c + s); B1 = -2 * A * ((A - 1) + (A + 1) * c);
                B2 = A * ((A + 1) + (A - 1) * c - s); A0 = (A + 1) - (A - 1) * c + s;
                A1 = 2 * ((A - 1) - (A + 1) * c);     A2 = (A + 1) - (A - 1) * c - s; break;
            case Type::HighPass:
                B0 = (1 + c) / 2; B1 = -(1 + c); B2 = (1 + c) / 2;
                A0 = 1 + al; A1 = -2 * c; A2 = 1 - al; break;
            case Type::LowPass: case Type::None: default:
                B0 = (1 - c) / 2; B1 = 1 - c; B2 = (1 - c) / 2;
                A0 = 1 + al; A1 = -2 * c; A2 = 1 - al; break;
        }
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    float process(float x) {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
    void reset() { z1 = z2 = 0; }
    double magnitudeDb(double f, double sr) const {
        const auto z = std::polar(1.0, -2 * kPi * f / sr);
        const auto h = (b0 + b1 * z + b2 * z * z) / (1.0 + a1 * z + a2 * z * z);
        return 20 * std::log10(std::max(1e-9, std::abs(h)));
    }
};

// ---------- Perfil de corrección (formato "ParametricEQ.txt" de AutoEq / Equalizer APO)
struct Profile {
    float preampDb = 0;
    int count = 0;
    std::array<Filter, kMaxFilters> filters {};
};

inline bool parseProfile(const std::string& text, Profile& out) {
    Profile p;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        std::istringstream in(line);
        in.imbue(std::locale::classic()); // punto decimal aunque el sistema use coma
        std::string tok;
        if (!(in >> tok)) continue;
        if (tok == "Preamp:") {
            float v; if (in >> v) p.preampDb = std::clamp(v, -40.0f, 20.0f);
            continue;
        }
        if (tok != "Filter") continue;
        Filter f; bool on = false, hasFc = false;
        while (in >> tok) {
            float v;
            if (tok == "ON") on = true;
            else if (tok == "PK" || tok == "PEQ") f.type = Type::Peak;
            else if (tok == "LS" || tok == "LSC") f.type = Type::LowShelf;
            else if (tok == "HS" || tok == "HSC") f.type = Type::HighShelf;
            else if (tok == "HP" || tok == "HPQ") f.type = Type::HighPass;
            else if (tok == "LP" || tok == "LPQ") f.type = Type::LowPass;
            else if (tok == "Fc")   { if (in >> v) { f.fc = v; hasFc = v > 0; } }
            else if (tok == "Gain") { if (in >> v) f.gainDb = std::clamp(v, -30.0f, 30.0f); }
            else if (tok == "Q")    { if (in >> v) f.q = std::clamp(v, 0.1f, 20.0f); }
        }
        if (on && hasFc && f.type != Type::None && p.count < kMaxFilters)
            p.filters[(size_t) p.count++] = f;
    }
    if (p.count == 0) return false;
    out = p;
    return true;
}

// ---------- Ambientes. Son aproximaciones diseñadas a mano, NO mediciones de salas reales.
struct Env {
    const char* name;
    std::array<Filter, 4> eq;   // respuesta del altavoz / cabina
    float trimDb;               // margen para los realces
    float cross;                // nivel del canal opuesto (0..1)
    float crossHz;              // sombra de la cabeza
    float reflGain, reflMs;     // primeras reflexiones: nivel y primer retardo
    float tailGain, rt60;       // cola de la sala
    float asymMs, asymDb;       // posición descentrada (asiento del conductor)
};

constexpr Filter none {};
inline Filter hp(float f, float q = 0.707f) { return { Type::HighPass, f, 0, q }; }
inline Filter lp(float f) { return { Type::LowPass, f, 0, 0.707f }; }
inline Filter pk(float f, float g, float q) { return { Type::Peak, f, g, q }; }
inline Filter ls(float f, float g) { return { Type::LowShelf, f, g, 0.707f }; }
inline Filter hs(float f, float g) { return { Type::HighShelf, f, g, 0.707f }; }

inline const std::vector<Env>& environments() {
    static const std::vector<Env> e {
        //  nombre                     EQ                                                      trim cross  Hz   refl  ms   cola  rt60  asym
        { "Sin simulación",           { none, none, none, none },                                  0, 0.0f,  1500, 0.0f,  5,  0.0f,  0.2f, 0, 0 },
        { "Monitores 5\" cercanos",   { hp(62), pk(110, 2, 1.0f), hs(12000, -1), none },          -1.8f, 0.45f, 1400, 0.16f, 4,  0.03f, 0.25f, 0, 0 },
        { "Monitores 8\" cercanos",   { hp(40), pk(80, 1.5f, 0.9f), hs(12000, -1), none },        -1.7f, 0.45f, 1400, 0.16f, 6,  0.04f, 0.28f, 0, 0 },
        { "Monitores grandes",        { hp(28), ls(90, 3), hs(10000, -1.5f), none },              -1.7f, 0.45f, 1300, 0.18f, 9,  0.06f, 0.35f, 0, 0 },
        { "Estudio de mezcla",        { hp(32), ls(100, 1.5f), hs(8000, -2), none },              -1.6f, 0.42f, 1300, 0.14f, 8,  0.07f, 0.30f, 0, 0 },
        { "Sala de mastering",        { hp(22), ls(70, 2), hs(6000, -2), none },                  -1.5f, 0.42f, 1200, 0.12f, 12, 0.08f, 0.40f, 0, 0 },
        { "Automóvil",                { ls(95, 8), pk(280, -3, 1.0f), pk(2200, 2, 1.4f), hs(9000, -4) }, -1.8f, 0.30f, 1800, 0.35f, 1.2f, 0.06f, 0.10f, 0.7f, -2.5f },
        { "Altavoces de laptop",      { hp(220), hp(220), pk(2500, 3, 1.0f), lp(14000) },         -1.5f, 0.60f, 2500, 0.10f, 2,  0.0f,  0.2f, 0, 0 },
        { "Teléfono",                 { hp(450, 0.9f), hp(450), pk(3000, 5, 1.2f), lp(9000) },   -0.9f, 0.95f, 8000, 0.0f,  2,  0.0f,  0.2f, 0, 0 },
        { "Club",                     { hp(30), ls(90, 7), pk(400, -2, 0.8f), hs(9000, -3) },    -1.4f, 0.55f, 1100, 0.30f, 17, 0.18f, 0.90f, 0, 0 },
    };
    return e;
}

struct Delay {
    std::vector<float> buf; int pos = 0;
    void prepare(int maxSamples) { buf.assign((size_t) maxSamples + 1, 0.0f); pos = 0; }
    void reset() { std::fill(buf.begin(), buf.end(), 0.0f); pos = 0; }
    void push(float x) { if (++pos >= (int) buf.size()) pos = 0; buf[(size_t) pos] = x; }
    float read(int d) const { int i = pos - d; if (i < 0) i += (int) buf.size(); return buf[(size_t) i]; }
};

// Motor de un ambiente. No reserva memoria fuera de prepare().
class Room {
public:
    static constexpr int kTaps = 4, kLines = 4;

    void prepare(double rate) {
        sr = rate;
        for (auto& d : src)  d.prepare(samples(80));
        for (auto& d : line) d.prepare(samples(80));
    }
    void set(int index, float amt) {
        const auto& list = environments();
        e = &list[(size_t) std::clamp(index, 0, (int) list.size() - 1)];
        amount = std::clamp(amt, 0.0f, 1.0f);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 4; ++i) eq[ch][i].set(e->eq[(size_t) i], sr, amount);
        trim = dbToGain(e->trimDb * amount);
        crossGain = e->cross * amount;
        headCoef  = (float) (1 - std::exp(-2 * kPi * e->crossHz / sr));
        reflCoef  = (float) (1 - std::exp(-2 * kPi * 5000 / sr));
        itd = samples(0.27);
        asymDelay = samples(e->asymMs * amount);
        asymGain  = dbToGain(e->asymDb * amount);
        static constexpr float tapMul[kTaps]  { 1.0f, 1.63f, 2.41f, 3.37f };
        static constexpr float lineMs[kLines] { 23.3f, 29.9f, 37.1f, 43.7f };
        for (int i = 0; i < kTaps; ++i) {
            tap[0][i] = samples(e->reflMs * tapMul[i]);
            tap[1][i] = samples(e->reflMs * tapMul[i] * 1.13f);
        }
        for (int i = 0; i < kLines; ++i) {
            len[i] = samples(lineMs[i]);
            fb[i] = (float) std::pow(10.0, -3.0 * (len[i] / sr) / e->rt60);
        }
    }
    // El eq solo se activa si hay cantidad > 0: en 0 % la señal pasa intacta.
    void process(float& l, float& r) {
        float x[2] { l, r };
        if (amount > 0)
            for (int ch = 0; ch < 2; ++ch)
                for (auto& f : eq[ch]) x[ch] = f.process(x[ch]);
        for (int ch = 0; ch < 2; ++ch) src[ch].push(x[ch] * trim);

        float out[2];
        for (int ch = 0; ch < 2; ++ch) {
            const int other = 1 - ch;
            head[ch] += headCoef * (src[other].read(itd) - head[ch]);
            out[ch] = (src[ch].read(0) + crossGain * head[ch]) / (1 + crossGain);
            float refl = 0;
            for (int i = 0; i < kTaps; ++i)
                refl += src[(i & 1) ? other : ch].read(tap[ch][i]) * (1.0f - 0.2f * (float) i);
            damp[ch] += reflCoef * (refl - damp[ch]);
            out[ch] += damp[ch] * e->reflGain * amount;
        }
        // Red de retardos realimentada (matriz de Hadamard 4x4)
        float s[kLines];
        for (int i = 0; i < kLines; ++i) s[i] = line[i].read(len[i] - 1) * fb[i];
        const float a = s[0] + s[1], b = s[0] - s[1], c = s[2] + s[3], d = s[2] - s[3];
        const float m[kLines] { (a + c) * 0.5f, (b + d) * 0.5f, (a - c) * 0.5f, (b - d) * 0.5f };
        for (int i = 0; i < kLines; ++i) line[i].push(src[i & 1].read(0) * 0.5f + m[i]);
        out[0] += (s[0] + s[2]) * e->tailGain * amount;
        out[1] += (s[1] + s[3]) * e->tailGain * amount;

        // Asiento del conductor: el lado derecho llega más tarde y más débil.
        right.push(out[1]);
        l = out[0];
        r = right.read(asymDelay) * asymGain;
    }
    void reset() {
        for (auto& ch : eq) for (auto& f : ch) f.reset();
        for (auto& d : src) d.reset();
        for (auto& d : line) d.reset();
        right.reset();
        head[0] = head[1] = damp[0] = damp[1] = 0;
    }
    void prepareAll(double rate) { prepare(rate); right.prepare(samples(5)); }

private:
    int samples(double ms) const { return (int) std::lround(ms * sr / 1000.0); }
    double sr = 48000;
    const Env* e = &environments()[0];
    float amount = 0, trim = 1, crossGain = 0, headCoef = 1, reflCoef = 1, asymGain = 1;
    float head[2] {}, damp[2] {}, fb[kLines] {};
    int itd = 0, asymDelay = 0, tap[2][kTaps] {}, len[kLines] {};
    Biquad eq[2][4];
    Delay src[2], line[kLines], right;
};

struct Settings {
    int env = 0;
    float envAmount = 1, correctionAmount = 1, outputDb = 0;
    bool mono = false, correction = true;
};

class Engine {
public:
    void prepare(double rate, const Settings& s) {
        sr = rate;
        for (auto& r : rooms) { r.prepareAll(rate); r.reset(); }
        active = 0; env = s.env; envAmt = s.envAmount;
        rooms[0].set(env, envAmt);
        fadeLen = std::max(1, (int) (rate * 0.03)); fade = 0;
        smooth = (float) (1 - std::exp(-1.0 / (rate * 0.01)));
        monoMix = s.mono ? 1.0f : 0.0f;
        gain = dbToGain(s.outputDb);
        corrMix = s.correction ? 1.0f : 0.0f;
        for (auto& ch : corr) for (auto& f : ch) f.reset();
        preamp = 1;
        dirty = true;
    }
    void setProfile(const Profile& p) { profile = p; dirty = true; }

    void process(float* left, float* right, int n, const Settings& s) {
        // Cambio de ambiente con fundido cruzado, sin chasquidos.
        if (fade == 0 && (s.env != env || std::abs(s.envAmount - envAmt) > 0.004f)) {
            env = s.env; envAmt = s.envAmount;
            auto& next = rooms[1 - active];
            next.reset(); next.set(env, envAmt);
            fade = fadeLen;
        }
        if (dirty || std::abs(s.correctionAmount - corrAmt) > 0.004f) {
            corrAmt = s.correctionAmount;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < kMaxFilters; ++i)
                    corr[ch][i].set(i < profile.count ? profile.filters[(size_t) i] : none, sr, corrAmt);
            preamp = dbToGain(profile.preampDb * corrAmt);
            dirty = false;
        }
        const float monoTarget = s.mono ? 1.0f : 0.0f, corrTarget = s.correction ? 1.0f : 0.0f;
        const float gainTarget = dbToGain(s.outputDb);

        for (int i = 0; i < n; ++i) {
            monoMix += smooth * (monoTarget - monoMix);
            corrMix += smooth * (corrTarget - corrMix);
            gain    += smooth * (gainTarget - gain);
            const float mid = 0.5f * (left[i] + right[i]);
            float l = left[i] + monoMix * (mid - left[i]);
            float r = right[i] + monoMix * (mid - right[i]);

            if (fade > 0) {
                float nl = l, nr = r;
                rooms[active].process(l, r);
                rooms[1 - active].process(nl, nr);
                const float t = 1.0f - (float) fade / (float) fadeLen;
                l += t * (nl - l); r += t * (nr - r);
                if (--fade == 0) active = 1 - active;
            } else {
                rooms[active].process(l, r);
            }

            float cl = l * preamp, cr = r * preamp;
            for (int k = 0; k < profile.count; ++k) {
                cl = corr[0][k].process(cl);
                cr = corr[1][k].process(cr);
            }
            left[i]  = (l + corrMix * (cl - l)) * gain;
            right[i] = (r + corrMix * (cr - r)) * gain;
        }
    }

private:
    double sr = 48000;
    Room rooms[2];
    Biquad corr[2][kMaxFilters];
    Profile profile;
    int active = 0, env = 0, fade = 0, fadeLen = 1;
    float envAmt = 1, corrAmt = 1, preamp = 1, monoMix = 0, corrMix = 1, gain = 1, smooth = 1;
    bool dirty = true;
};

} // namespace hc
