// DVIANCE Glue — moteur DSP (identique au JSFX DVIANCE_Glue.jsfx)
// Aucune dépendance JUCE : testable en ligne de commande.
#pragma once
#include <cmath>
#include <algorithm>

namespace dviance
{

class GlueDSP
{
public:
    struct Params
    {
        float glue = 50, grit = 50, mood = 0, tone = 50, mix = 100, outDb = 0;
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        reset();
        setParams (current);
    }

    void reset()
    {
        eF = eS = fF = pL = pR = 0;
        dxL = dxR = dyL = dyR = lL = lR = 0;
        hvL = hvR = 0;
        hc = 0;
        gr = 0;
        grMeter = 0;
    }

    void setParams (const Params& p)
    {
        current = p;
        const double m = p.mood / 100.0;
        const double g = p.glue / 100.0 - 0.5;
        const double k = p.grit / 100.0;
        hi = std::max (g, 0.0) * 2.0;

        auto lin = [m] (double a, double b) { return a + (b - a) * m; };
        auto lg  = [] (double a, double b, double t) { return a * std::pow (b / a, t); };

        attms  = lg (2.91, 0.131, m);
        attSms = lg (129.5, 90.4, m);
        relFms = lg (254.4, 189.9, m);
        relSms = lg (840.2, 796.1, m);
        const double rip0   = lin (0.018, 0.763);
        const double thr0   = lin (-37.4, -36.1);
        ratio               = lin (28.7, 25.0);
        knee                = lin (8.38, 8.44);
        const double drive0 = lin (1.07, 7.54);
        const double bias0  = lin (0.497, 0.23);
        const double bits0  = lin (10.5, 7.92);
        const double crush0 = lin (0.93, 6.98);
        B                   = lin (0.189, 0.533);
        const double lpf0   = lg (2506, 2524, m);

        const double t = p.tone / 100.0;
        double lpf = t < 0.5 ? lg (800, lpf0, t * 2) : lg (lpf0, 18000, (t - 0.5) * 2);
        lpf = std::min (lpf, 0.45 * sr);

        relstretch = 10 * hi;
        inv = 0.6 * hi * hi;

        thr   = thr0 - 40 * g;
        drive = drive0 * std::pow (2.0, 2 * g);
        crush = crush0 * (1 + hi);
        srmax = 10 * hi * m * k;

        rip  = std::clamp (rip0 * 2 * k + 0.05 * (k - 0.5), 0.0, 0.95);
        bias = std::min (bias0 * 2 * k, 0.6);
        bits = bits0 - 6 * (k - 0.5);

        att  = coef (attms);
        attS = coef (attSms);
        relF = coef (relFms);
        relS = coef (relSms);
        lc   = 1 - std::exp (-2 * 3.14159265358979323846 * lpf / sr);

        makeup = std::max (-12 - thr, 0.0) * (1 - 1 / ratio);
        tb = th (bias);
        nrm = 1 - tb * tb;
        wet = p.mix / 100.0;
        og = std::pow (10.0, p.outDb / 20.0);
        wg = std::pow (10.0, (7 * m + (-2.2 + 12.7 * m) * hi + (32 - 17.4 * m) * hi * hi) / 20.0);
    }

    inline void processSample (float& l, float& r)
    {
        const double inL = l, inR = r;

        // Détecteur en feedback (sortie précédente, stéréo lié)
        const double d = std::max (std::abs (pL), std::abs (pR));
        double rF = relF, rS = relS;
        if (relstretch > 0)
        {
            const double st = 1 + relstretch * std::min (gr / 20, 1.0);
            rF = coef (relFms * st);
            rS = coef (relSms * st);
        }
        eF = d > eF ? att * eF + (1 - att) * d : rF * eF + (1 - rF) * d;
        eS = d > eS ? attS * eS + (1 - attS) * d : rS * eS + (1 - rS) * d;
        const double e = std::max (eF, eS);
        const double ed = (1 - rip) * e + rip * d;

        gr = gc (20 * std::log10 (ed + 1e-9));

        // Surcompression façon Pop (feedforward, haut de Glue)
        double gi = 0;
        if (inv > 0)
        {
            const double di = std::max (std::abs (inL), std::abs (inR));
            fF = di > fF ? att * fF + (1 - att) * di : rF * fF + (1 - rF) * di;
            gi = inv * std::max (20 * std::log10 (fF + 1e-9) - thr, 0.0);
        }
        const double gain = std::pow (10.0, (makeup - gr - gi) / 20);
        const double ug = std::pow (10.0, gi / 20);

        // Drive inversé
        const double dr = drive * (1 + B * gr / 6);
        const double vL = sat (inL * gain, dr);
        const double vR = sat (inR * gain, dr);
        pL = vL * ug;
        pR = vR * ug;

        // DC block + passe-bas
        const double yL = vL - dxL + 0.995 * dyL; dxL = vL; dyL = yL;
        const double yR = vR - dxR + 0.995 * dyR; dxR = vR; dyR = yR;
        lL += lc * (yL - lL);
        lR += lc * (yR - lR);

        // Crush qui respire avec la réduction de gain
        const double amt = std::min (gr / 24, 1.0);
        const double q = std::pow (2.0, std::max (bits - crush * amt, 3.0) - 1);
        const double sc = (1 - hi) + hi * dr * nrm;
        const int div = 1 + (int) std::floor (srmax * amt);
        if (hc <= 0)
        {
            hvL = std::floor (lL * sc * q + 0.5) / (q * sc);
            hvR = std::floor (lR * sc * q + 0.5) / (q * sc);
            hc = div;
        }
        hc -= 1;

        l = (float) (og * (wet * wg * hvL + (1 - wet) * inL));
        r = (float) (og * (wet * wg * hvR + (1 - wet) * inR));

        grMeter = gr + gi;
    }

    double getGainReductionDb() const { return grMeter; }

private:
    static double th (double x)
    {
        x = std::clamp (x, -20.0, 20.0);
        return std::tanh (x);
    }
    double coef (double ms) const { return std::exp (-1 / (ms * 0.001 * sr)); }
    double sat (double v, double dr) const { return (th (dr * v + bias) - tb) / (dr * nrm); }
    double gc (double xdb) const
    {
        const double o = xdb - thr;
        if (o < -knee * 0.5) return 0;
        if (o > knee * 0.5) return o * (1 - 1 / ratio);
        return (1 - 1 / ratio) * (o + knee * 0.5) * (o + knee * 0.5) / (2 * knee);
    }

    double sr = 44100;
    Params current;

    // coefficients
    double attms = 3, attSms = 100, relFms = 200, relSms = 800;
    double att = 0, attS = 0, relF = 0, relS = 0, lc = 1;
    double rip = 0, thr = -30, ratio = 4, knee = 8, drive = 1, bias = 0, bits = 16, crush = 0, B = 0;
    double srmax = 0, relstretch = 0, inv = 0, hi = 0, makeup = 0, tb = 0, nrm = 1, wet = 1, og = 1, wg = 1;

    // état
    double eF = 0, eS = 0, fF = 0, pL = 0, pR = 0;
    double dxL = 0, dxR = 0, dyL = 0, dyR = 0, lL = 0, lR = 0, hvL = 0, hvR = 0;
    int hc = 0;
    double gr = 0, grMeter = 0;
};

} // namespace dviance
