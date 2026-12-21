#pragma once
// Bloody Rabbit - DSP core. Pure C++ (no JUCE dependency).
#include <algorithm>
#include <cmath>

namespace br
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToLin (float db) { return std::pow (10.0f, db / 20.0f); }

//==============================================================================
struct OnePoleLP
{
    float a = 0.1f, z = 0.0f;
    void set (double fs, double fc) { a = (float) (1.0 - std::exp (-2.0 * kPi * fc / fs)); }
    void reset() { z = 0.0f; }
    float process (float x) { z += a * (x - z); return z; }
};

struct OnePoleHP
{
    OnePoleLP lp;
    void set (double fs, double fc) { lp.set (fs, fc); }
    void reset() { lp.reset(); }
    float process (float x) { return x - lp.process (x); }
};

//==============================================================================
// RBJ biquad, transposed direct form II
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0.0f; }

    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void setRaw (double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
        a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }

    void lowShelf (double fs, double f, double dB, double S = 0.7)
    {
        const double A = std::pow (10.0, dB / 40.0), w = 2.0 * kPi * f / fs;
        const double c = std::cos (w), s = std::sin (w);
        const double al = s / 2.0 * std::sqrt ((A + 1.0 / A) * (1.0 / S - 1.0) + 2.0);
        const double t = 2.0 * std::sqrt (A) * al;
        setRaw (A * ((A + 1) - (A - 1) * c + t), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - t),
                (A + 1) + (A - 1) * c + t, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - t);
    }

    void highShelf (double fs, double f, double dB, double S = 0.7)
    {
        const double A = std::pow (10.0, dB / 40.0), w = 2.0 * kPi * f / fs;
        const double c = std::cos (w), s = std::sin (w);
        const double al = s / 2.0 * std::sqrt ((A + 1.0 / A) * (1.0 / S - 1.0) + 2.0);
        const double t = 2.0 * std::sqrt (A) * al;
        setRaw (A * ((A + 1) + (A - 1) * c + t), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - t),
                (A + 1) - (A - 1) * c + t, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - t);
    }

    void peak (double fs, double f, double dB, double Q)
    {
        const double A = std::pow (10.0, dB / 40.0), w = 2.0 * kPi * f / fs;
        const double c = std::cos (w), al = std::sin (w) / (2.0 * Q);
        setRaw (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }

    void lowpass (double fs, double f, double Q)
    {
        const double w = 2.0 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2.0 * Q);
        setRaw ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
};

//==============================================================================
// Smoothed value (one pole)
struct Smooth
{
    float cur = 0.0f, target = 0.0f, coef = 0.01f;
    void init (double fs, double ms) { coef = (float) (1.0 - std::exp (-1.0 / (ms * 0.001 * fs))); }
    void set (float t, bool snap = false) { target = t; if (snap) cur = t; }
    float next() { cur += coef * (target - cur); return cur; }
};

//==============================================================================
// Tight noise gate (runs at the host sample rate, before the amp)
class NoiseGate
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        envDecay    = (float) std::exp (-1.0 / (0.008  * fs));
        attackCoef  = (float) (1.0 - std::exp (-1.0 / (0.0004 * fs)));
        releaseCoef = (float) (1.0 - std::exp (-1.0 / (0.030  * fs)));
        holdSamples = (int) (0.012 * fs);
        reset();
    }

    void reset() { env = 0.0f; gain = 0.0f; hold = 0; open = false; }

    void setThresholdDb (float db)
    {
        openLevel  = dbToLin (db);
        closeLevel = openLevel * 0.708f; // 3 dB hysteresis
    }

    float process (float x)
    {
        const float a = std::fabs (x);
        env = a > env ? a : env * envDecay;

        if (! open)
        {
            if (env > openLevel) { open = true; hold = holdSamples; }
        }
        else
        {
            if (env > closeLevel)  hold = holdSamples;
            else if (hold > 0)     --hold;
            else                   open = false;
        }

        const float target = open ? 1.0f : 0.0f;
        gain += (target > gain ? attackCoef : releaseCoef) * (target - gain);
        return x * gain;
    }

private:
    double fs = 44100.0;
    float env = 0, gain = 0, openLevel = 0.003f, closeLevel = 0.002f;
    float envDecay = 0.99f, attackCoef = 0.1f, releaseCoef = 0.01f;
    int hold = 0, holdSamples = 500;
    bool open = false;
};

//==============================================================================
struct AmpParams
{
    bool  dirty = true;
    float gain = 5, bass = 5, mid = 5, treble = 5, presence = 5; // 0..10
    bool  odOn = false;
    float odDrive = 5, odTone = 5, odLevel = 5;                   // 0..10
};

// Overdrive pedal + clean/dirty preamp + tone stack + power amp.
// Must be run at the OVERSAMPLED rate (prepare() gets that rate).
class Amp
{
public:
    void prepare (double osRate)
    {
        fs = osRate;
        for (auto* s : { &sCleanGain, &sG1, &sG2, &sDirtyMix, &sOdMix, &sOdG, &sOdLevel })
            s->init (fs, 12.0);

        odPreHP.set (fs, 80.0);   odHP.set (fs, 720.0);   odDC.set (fs, 20.0);
        cleanHP.set (fs, 50.0);   dirtyHP.set (fs, 95.0);
        dc1.set (fs, 25.0); dc2.set (fs, 25.0); dc3.set (fs, 25.0);
        lp1.set (fs, 6500.0); lp2.set (fs, 5500.0);
        hpInter.set (fs, 140.0);
        fizz.lowpass (fs, 7000.0, 0.6);
        reset();
        needSnap = true;
    }

    void reset()
    {
        for (auto* l : { &odPreHP.lp, &odHP.lp, &odDC.lp, &cleanHP.lp, &dirtyHP.lp, &dc1.lp, &dc2.lp, &dc3.lp, &hpInter.lp })
            l->reset();
        odLP.reset(); lp1.reset(); lp2.reset();
        fizz.reset();
        for (auto* b : { &cBass, &cMid, &cTreble, &dBass, &dMid, &dTreble, &cPres, &dPres }) b->reset();
    }

    void update (const AmpParams& p)
    {
        const float g = p.gain / 10.0f;

        sCleanGain.set (dbToLin (8.0f + 16.0f * g), needSnap);
        sG1.set        (dbToLin (2.0f + 36.0f * g), needSnap);
        sG2.set        (dbToLin (6.0f + 10.0f * g), needSnap);
        sDirtyMix.set  (p.dirty ? 1.0f : 0.0f, needSnap);

        // Overdrive (Tube-Screamer style: mid-hump clipping stage + tone + level)
        const float d = p.odDrive / 10.0f, t = p.odTone / 10.0f, l = p.odLevel / 10.0f;
        sOdMix.set   (p.odOn ? 1.0f : 0.0f, needSnap);
        sOdG.set     (1.0f + 40.0f * d * d, needSnap);
        sOdLevel.set (dbToLin (-18.0f + 30.0f * l), needSnap);
        odLP.set (fs, 700.0 * std::pow (10.0, (double) t));

        // Tone stacks (different voicing per channel)
        const double b = (p.bass - 5.0f) * 2.4, m = (p.mid - 5.0f) * 2.4, tr = (p.treble - 5.0f) * 2.4;
        cBass.lowShelf (fs, 120.0, b);  cMid.peak (fs, 500.0, m, 0.8);  cTreble.highShelf (fs, 3000.0, tr);
        dBass.lowShelf (fs, 100.0, b);  dMid.peak (fs, 700.0, m, 0.9);  dTreble.highShelf (fs, 3500.0, tr);

        const double pr = p.presence / 10.0 * 9.0;
        cPres.highShelf (fs, 4500.0, pr);
        dPres.highShelf (fs, 4000.0, pr);

        needSnap = false;
    }

    float process (float x)
    {
        // ---------------- Overdrive pedal ----------------
        const float odMix = sOdMix.next(), odG = sOdG.next(), odLevel = sOdLevel.next();
        float o = odPreHP.process (x);
        o = o + odHP.process (o) * (odG - 1.0f);        // gain rises above ~720 Hz
        o = std::tanh (o) * 0.7f;                         // soft clip
        o = odLP.process (o);                             // tone
        o = odDC.process (o) * odLevel;
        x = x * (1.0f - odMix) + o * odMix;

        // ---------------- Clean channel ----------------
        float c = cleanHP.process (x) * sCleanGain.next();
        c = std::tanh (c);
        c = cTreble.process (cMid.process (cBass.process (c)));
        c = std::tanh (c * 0.9f) / 0.9f;
        c = cPres.process (c);

        // ---------------- Dirty channel ----------------
        const float g1 = sG1.next(), g2 = sG2.next();
        float d = dirtyHP.process (x) * g1;
        d = asymClip (d);
        d = lp1.process (dc1.process (d));
        d = hpInter.process (d) * g2;
        d = asymClip (d);
        d = lp2.process (dc2.process (d));
        d = std::tanh (d * 3.0f);
        d = dc3.process (d) * 0.5f;
        d = fizz.process (d);
        d = dTreble.process (dMid.process (dBass.process (d)));
        d = std::tanh (d * 1.5f) / 1.5f;
        d = dPres.process (d);

        const float mix = sDirtyMix.next();
        float out = (c * (1.0f - mix) + d * mix * 0.8f) * 0.9f;
        if (! std::isfinite (out)) out = 0.0f;
        return out;
    }

private:
    static float asymClip (float x) { return std::tanh (x + 0.10f) - 0.0996680f; }

    double fs = 44100.0;
    bool needSnap = true;
    Smooth sCleanGain, sG1, sG2, sDirtyMix, sOdMix, sOdG, sOdLevel;
    OnePoleHP odPreHP, odHP, odDC, cleanHP, dirtyHP, dc1, dc2, dc3, hpInter;
    OnePoleLP odLP, lp1, lp2;
    Biquad fizz, cBass, cMid, cTreble, dBass, dMid, dTreble, cPres, dPres;
};

} // namespace br
