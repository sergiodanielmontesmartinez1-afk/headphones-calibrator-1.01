#include "Dsp.h"
#include <cstdio>
#include <cstdlib>
using namespace hc;

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FALLA linea %d: %s\n", __LINE__, #c); ++failures; } } while (0)

// Nivel en dB de un seno estable tras pasar por el motor.
static double level(const Settings& s, const Profile& p, double f, int side = 0, bool onlyLeft = false, double sr = 48000) {
    Engine e; e.prepare(sr, s); e.setProfile(p);
    std::vector<float> l((size_t) sr), r((size_t) sr);
    for (size_t i = 0; i < l.size(); ++i) {
        l[i] = 0.25f * (float) std::sin(2 * kPi * f * (double) i / sr);
        r[i] = onlyLeft ? 0.0f : l[i];
    }
    e.process(l.data(), r.data(), (int) l.size(), s);
    auto& out = side == 0 ? l : r;
    double sum = 0;
    for (size_t i = out.size() / 2; i < out.size(); ++i) sum += (double) out[i] * out[i];
    return 10 * std::log10(sum / (out.size() / 2.0) / (0.25 * 0.25 / 2) + 1e-20);
}

int main() {
    Profile p;
    CHECK(parseProfile("Preamp: -6 dB\r\nFilter 1: ON PK Fc 1000 Hz Gain 6 dB Q 1.0\r\n"
                       "Filter 2: OFF PK Fc 200 Hz Gain 12 dB Q 1\r\n"
                       "Filter 3: ON LSC Fc 105 Hz Gain 4.5 dB Q 0.70\r\n", p));
    CHECK(p.count == 2 && p.preampDb == -6.0f);
    Profile bad;
    CHECK(!parseProfile("hola", bad));
    CHECK(!parseProfile("Filter 1: ON PK Fc nan Hz Gain x", bad));

    Settings s;
    CHECK(std::abs(level(s, {}, 1000)) < 0.01);                 // neutro
    CHECK(std::abs(level(s, p, 1000)) < 0.15);                  // +6 con preamp -6
    CHECK(std::abs(level(s, p, 8000) + 6) < 0.15);
    s.correction = false; CHECK(std::abs(level(s, p, 8000)) < 0.01);
    s.correction = true; s.correctionAmount = 0; CHECK(std::abs(level(s, p, 8000)) < 0.01);
    s = {};
    CHECK(level(s, {}, 1000, 1, true) < -100);                  // sin fuga al otro canal
    s.mono = true;
    CHECK(std::abs(level(s, {}, 1000, 1, true) + 6.02) < 0.05); // mono = (L+R)/2
    s = {}; s.env = 6; s.envAmount = 0;
    CHECK(std::abs(level(s, {}, 1000)) < 0.01);                 // ambiente al 0 % = transparente
    s.env = 8; s.envAmount = 1;
    CHECK(level(s, {}, 80) < -20);                              // el telefono no tiene graves

    // Estabilidad: todos los ambientes, varias frecuencias de muestreo, cambios en marcha.
    std::srand(1);
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 }) {
        Engine e; Settings st; e.prepare(sr, st); e.setProfile(p);
        float peak = 0; bool finite = true;
        for (int block = 0; block < 600; ++block) {
            float l[256], r[256];
            for (int i = 0; i < 256; ++i) {
                const bool silent = block > 400;
                l[i] = silent ? 0 : (std::rand() / (float) RAND_MAX - 0.5f) * 0.2f;
                r[i] = silent ? 0 : (std::rand() / (float) RAND_MAX - 0.5f) * 0.2f;
            }
            if (block < 400 && block % 37 == 0) {
                st.env = (block / 37) % (int) environments().size();
                st.mono = !st.mono; st.envAmount = (block % 3) / 2.0f;
            }
            e.process(l, r, 256, st);
            for (int i = 0; i < 256; ++i) {
                finite = finite && std::isfinite(l[i]) && std::isfinite(r[i]);
                peak = std::max({ peak, std::abs(l[i]), std::abs(r[i]) });
            }
        }
        CHECK(finite); CHECK(peak < 1.0f);
    }
    for (size_t i = 0; i < environments().size(); ++i) {
        Settings t; t.env = (int) i;
        std::printf("%-26s 60Hz %6.1f  1kHz %6.1f  10kHz %6.1f dB\n", environments()[i].name,
                    level(t, {}, 60), level(t, {}, 1000), level(t, {}, 10000));
    }
    std::printf(failures ? "%d fallas\n" : "OK\n", failures);
    return failures ? 1 : 0;
}
