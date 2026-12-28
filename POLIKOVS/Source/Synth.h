#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

struct Params {
  float lfoRate, lfoWave, tune, glide, volume, duo,
        o1Range, o1Wave, o1Mod, o1Xmod, o2Range, o2Wave, o2Mod, detune,
        mix1, mix2, noise, fA, fD, fS, fR, fLoop, cutoff, reso, bp, fMod, fEnv,
        aA, aD, aS, aR, aLoop, aMod, drone;
};

struct Env {
  float v = 0; int stage = 0; // 0 reposo, 1 ataque, 2 caida, 3 liberacion
  float run(bool gate, float a, float d, float s, bool loop, float sr) {
    auto coef = [sr](float k, float max) { return 1.f - std::exp(-1.f / ((0.002f + k*k*max) * sr * 0.3f)); };
    if (!gate && stage) stage = 3;
    if (gate && (stage == 0 || stage == 3)) stage = 1;
    if (stage == 1) { v += (1.3f - v) * coef(a, 5); if (v >= 1) { v = 1; stage = 2; } }
    else if (stage == 2) { float t = loop ? 0.f : s; v += (t - v) * coef(d, 8); if (loop && v < 0.02f) stage = 1; }
    else if (stage == 3) { v -= v * coef(d, 8); if (v < 0.0001f) { v = 0; stage = 0; } }
    return v;
  }
};

struct Synth {
  std::vector<int> held; float sr = 44100, bend = 0, wheel = 0;
  float p1 = 0, p2 = 0, lp = 0, lfo = 0, rnd = 0, n1 = 60, n2 = 60, s1 = 0, s2 = 0, last2 = 0, prev = 0;
  bool pedal = false; std::vector<int> sustained; Env fe, ae;

  void reset(float rate) { sr = rate * 2; held.clear(); sustained.clear(); pedal = false; s1 = s2 = prev = 0; fe = {}; ae = {}; }
  static void erase(std::vector<int>& v, int n) { v.erase(std::remove(v.begin(), v.end(), n), v.end()); }
  void noteOn(int n) { erase(sustained, n); erase(held, n); held.push_back(n); fe.stage = ae.stage = 1; }
  void noteOff(int n) { if (pedal) sustained.push_back(n); else erase(held, n); }
  void setPedal(bool on) { pedal = on; if (!on) { for (int n : sustained) erase(held, n); sustained.clear(); } }
  static float white() { return 2.f * std::rand() / (float) RAND_MAX - 1.f; }

  static float blep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t*t - 1; }
    if (t > 1 - dt) { t = (t - 1) / dt; return t*t + t + t + 1; }
    return 0;
  }
  static float osc(float t, float dt, int wave) { // triangulo, sierra, cuadrada, pulso, pulso estrecho
    if (wave == 0) return 4 * std::abs(t - 0.5f) - 1;
    if (wave == 1) return 2*t - 1 - blep(t, dt);
    float w = wave == 2 ? 0.5f : wave == 3 ? 0.25f : 0.1f;
    return (t < w ? 1.f : -1.f) + blep(t, dt) - blep(std::fmod(t + 1 - w, 1.f), dt) - (2*w - 1);
  }

  float tick(const Params& p) { // a 2x la frecuencia del host
    bool gate = !held.empty();
    if (gate) {
      int lo = held.back(), hi = lo;
      if (p.duo > 0.5f) { lo = *std::min_element(held.begin(), held.end()); hi = *std::max_element(held.begin(), held.end()); }
      float c = p.glide < 0.001f ? 1.f : 1.f - std::exp(-1.f / (p.glide*p.glide * sr));
      n1 += (lo - n1) * c; n2 += (hi - n2) * c;
    }
    lfo += (0.1f + p.lfoRate*p.lfoRate * 40) / sr;
    if (lfo >= 1) { lfo -= 1; rnd = white(); }
    int w = (int) p.lfoWave;
    float m = w == 0 ? 4 * std::abs(lfo - 0.5f) - 1 : w == 1 ? (lfo < 0.5f ? 1.f : -1.f) : w == 2 ? rnd : white();

    auto freq = [&](float note, float range, float semis) {
      return 440.f * std::pow(2.f, (note - 69 + 12 * ((int) range - 1) + p.tune * 7 + bend * 2 + semis) / 12.f); };
    float d2 = std::min(0.45f, freq(n2, p.o2Range, p.detune * 7 + m * (p.o2Mod*p.o2Mod + wheel*0.08f) * 12) / sr);
    p2 = std::fmod(p2 + d2, 1.f);
    float o2 = osc(p2, d2, (int) p.o2Wave);
    float d1 = freq(n1, p.o1Range, m * (p.o1Mod*p.o1Mod + wheel*0.08f) * 12) / sr;
    d1 = std::min(0.45f, d1 * std::pow(2.f, last2 * p.o1Xmod * p.o1Xmod * 2));
    last2 = o2; p1 = std::fmod(p1 + d1, 1.f);
    float x = 0.6f * (osc(p1, d1, (int) p.o1Wave) * p.mix1 + o2 * p.mix2 + white() * p.noise) + white() * 1e-5f;

    float f = fe.run(gate, p.fA, p.fD, p.fS, p.fLoop > 0.5f, sr);
    if (p.fLoop < 0.5f && fe.stage == 3) f = fe.v -= fe.v * (1.f - std::exp(-1.f / ((0.002f + p.fR*p.fR*8) * sr * 0.3f)));
    float hz = 20 * std::pow(2.f, p.cutoff * 10 + p.fEnv * f * 7 + m * p.fMod * 3);
    float g = std::tan(3.14159265f * std::min(std::max(hz, 20.f), sr * 0.22f) / sr);
    float k = 1.8f * (1 - p.reso) - 0.04f;
    float hp = (x - (k + g) * s1 - s2) / (1 + g * (g + k));
    float band = g*hp + s1; s1 = std::tanh(band + g*hp);
    float low = g*band + s2; s2 = low + g*band;

    bool drone = p.drone > 0.5f;
    float a = ae.run(gate, p.aA, gate ? p.aD : p.aR, p.aS, p.aLoop > 0.5f, sr);
    float amp = (drone ? 1.f : a) * (1 - p.aMod * (0.5f + 0.5f * m));
    return std::tanh((p.bp > 0.5f ? band : low) * amp) * p.volume;
  }
  float next(const Params& p) { float a = tick(p), b = tick(p), out = 0.25f*prev + 0.5f*a + 0.25f*b; prev = b; return out; }
};
