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

    void highpass (double fs, double f, double Q)
    {
        const double w = 2.0 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2.0 * Q);
        setRaw ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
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
    float gain = 5, bass = 5, mid = 5, treble = 5, presence = 5; // 0..10, noon = 5
};

// Brutal high-gain preamp, identified from a reference recording (DI -> reference amp).
// Runs at the OVERSAMPLED rate (prepare() receives that rate).
class Amp
{
public:
    void prepare (double osRate)
    {
        fs = osRate;
        for (auto* s : { &sG1, &sG2, &sG3 }) s->init (fs, 12.0);

        // pre-distortion shaping
        preLs.lowShelf (fs, 150.0, -3.1680);
        prePk.peak (fs, 800.0000, 6.8640, 0.6710);
        tight.highpass (fs, 129.7492, 0.75);

        // inter-stage filters
        dc1.set (fs, 25.0); dc2.set (fs, 25.0); dc3.set (fs, 25.0); dc4.set (fs, 25.0);
        lp1.set (fs, 3724.9562); lp2.set (fs, 4610.1290); lp3.set (fs, 1542.7334);
        hpInter.set (fs, 1200.0000); hp3.set (fs, 788.7715);

        // voicing EQ (fitted to the reference tone with every knob at noon)
        voLs.lowShelf  (fs, 212.7231, 16.0000);
        voPk1.peak     (fs, 210.0150, -11.3159, 1.1191);
        voPk2.peak     (fs, 500.0000, -12.0000, 0.5397);
        voPk3.peak     (fs, 1704.4207, 1.5997, 3.0000);
        voHs.highShelf (fs, 4323.9934, 11.7276);
        voLp.lowpass   (fs, 7657.5981, 0.8754);
        voGain = dbToLin (-14.5683f + kTrimDb);

        reset();
        needSnap = true;
    }

    void reset()
    {
        preLs.reset(); prePk.reset(); tight.reset();
        for (auto* l : { &dc1.lp, &dc2.lp, &dc3.lp, &dc4.lp, &hpInter.lp, &hp3.lp }) l->reset();
        lp1.reset(); lp2.reset(); lp3.reset();
        for (auto* b : { &voLs, &voPk1, &voPk2, &voPk3, &voHs, &voLp, &tBass, &tMid, &tTreble, &tPres }) b->reset();
    }

    void update (const AmpParams& p)
    {
        const float k = p.gain - 5.0f;               // noon = the reference setting
        sG1.set (dbToLin (43.8000f + 3.0f * k), needSnap);
        sG2.set (dbToLin (6.6000f + 1.0f * k), needSnap);
        sG3.set (dbToLin (21.8000f + 0.6f * k), needSnap);

        tBass.lowShelf   (fs, 100.0, (p.bass - 5.0f) * 2.4);
        tMid.peak        (fs, 700.0, (p.mid - 5.0f) * 2.4, 0.9);
        tTreble.highShelf (fs, 3500.0, (p.treble - 5.0f) * 2.4);
        tPres.highShelf  (fs, 4000.0, (p.presence - 5.0f) * 1.8);
        needSnap = false;
    }

    float process (float x)
    {
        const float g1 = sG1.next(), g2 = sG2.next(), g3 = sG3.next();

        float d = tight.process (preLs.process (prePk.process (x)));
        d = clip1 (d * g1);                                // stage 1
        d = lp1.process (dc1.process (d));
        d = clip1 (hpInter.process (d) * g2);              // stage 2
        d = lp2.process (dc2.process (d));
        d = std::tanh (hp3.process (d) * g3);              // stage 3
        d = lp3.process (dc3.process (d));
        d = std::tanh (d * 13.5519f);                    // stage 4
        d = dc4.process (d) * 0.5f;

        d = voLp.process (voHs.process (voPk3.process (voPk2.process (voPk1.process (voLs.process (d))))));
        d *= voGain;
        d = tTreble.process (tMid.process (tBass.process (d)));
        d = tPres.process (d);
        return std::isfinite (d) ? d : 0.0f;
    }

    static constexpr float kTrimDb = 0.56f;   // overall output trim (calibrated against the reference)

private:
    static float clip1 (float x)
    {
        const float bias = 0.1056f, h = 0.0660f;
        const float t  = std::tanh (x + bias) - std::tanh (bias);
        const float hc = std::fmax (-1.0f, std::fmin (1.0f, x + bias)) - std::fmax (-1.0f, std::fmin (1.0f, bias));
        return (1.0f - h) * t + h * hc;
    }

    double fs = 44100.0;
    bool needSnap = true;
    float voGain = 1.0f;
    Smooth sG1, sG2, sG3;
    OnePoleHP dc1, dc2, dc3, dc4, hpInter, hp3;
    OnePoleLP lp1, lp2, lp3;
    Biquad preLs, prePk, tight, voLs, voPk1, voPk2, voPk3, voHs, voLp, tBass, tMid, tTreble, tPres;
};

} // namespace br
