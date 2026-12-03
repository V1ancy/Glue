// DVIANCE Glue — moteur DSP v2 "pompe" (identique au JSFX DVIANCE_Glue.jsfx)
// Condensateur façon Level-Loc : charge rapide, décharge lente en dB/s, ralentie quand il
// sature et par une mémoire de quelques secondes. Physics : ressort sur l'enveloppe
// (dépassement, oscillation). Sag : effondrement façon tube saturé quand on joue plus fort.
// Suivi d'une saturation asymétrique, d'un passe-bas et d'un crush.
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
        float glue = 50, grit = 50, mood = 0, tone = 50, mix = 100, outDb = 0, physics = 30, sag = 0;
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        reset();
        setParams (current);
    }

    void reset()
    {
        cdb = -120; mem = 0; pL = pR = 0;
        dxL = dxR = dyL = dyR = lL = lR = 0;
        sy = 0; sv = 0; senv = -60; slong = -60; oenv = 0; sagd = 0;
        grMeter = 0;
    }

    void setParams (const Params& p)
    {
        current = p;
        // Valeurs ajustées sur les pédales : Found (Lost + Found) -> Bad Mood
        static const double QF[14] = { -31.483, 0.658, 2.018, 36.168, 0.061, 0.316, 3.019, 0.293, 1.208, 0.023, 11.473, 0.53, 2121.074, 1.536 };
        static const double QB[14] = { -12.63, 0.979, 5.657, 55.117, 2.171, 1.504, 4.9, 0.454, 11.043, 0.009, 7.999, 5.355, 2259.905, 39.953 };
        // Compensation de volume (dB), mood {0,50,100} x glue {0,25,50,75,100}
        static const double CT[3][5] = { { 2.1, 7.0, 12.5, 19.9, 27.9 }, { -6.8, -3.7, 1.3, 5.9, 11.5 }, { 1.1, 3.3, 5.0, 8.0, 10.2 } };

        const double m = p.mood / 100.0;
        const double g = p.glue / 100.0 - 0.5;
        const double k = p.grit / 100.0;
        hi = std::max (g, 0.0) * 2.0;

        auto lin = [m] (int i) { return QF[i] + (QB[i] - QF[i]) * m; };
        auto lg  = [m] (int i) { return QF[i] * std::pow (QB[i] / QF[i], m); };

        const double thr0 = lin (0), slope0 = lin (1), attms = lg (2), rel0 = lg (3);
        const double sat0 = lin (4), mem0 = lin (5), mems = lg (6), rip0 = lin (7);
        const double drive0 = lg (8), bias0 = lin (9), bits0 = lin (10), crush0 = lin (11);
        const double lpf0 = lg (12);
        makeup = lin (13);

        const double t = p.tone / 100.0;
        double lpf = t < 0.5 ? lpf0 * std::pow (800.0 / lpf0, 1 - 2 * t)
                             : lpf0 * std::pow (18000.0 / lpf0, 2 * t - 1);
        lpf = std::min (lpf, 0.45 * sr);

        thr   = thr0 - 40 * std::min (g, 0.0) - 10 * hi;
        slope = slope0 + (1.2 - slope0) * hi;
        rel   = rel0 * (1 + hi);
        satk  = sat0 * (1 - hi) + 0.5 * hi;
        memk  = mem0 * (1 - hi) + 0.5 * hi;
        drive = drive0 * std::pow (2.0, 1.5 * g);
        crush = crush0 * (1 + hi);
        rip   = std::clamp (rip0 * 2 * k, 0.0, 0.9);
        bias  = std::min (std::max (bias0, 0.03) * 4 * k, 0.6);
        bits  = bits0 - 6 * (k - 0.5);

        att  = 1 - std::exp (-1 / (attms * 0.001 * sr));
        memc = 1 - std::exp (-1 / (mems * sr));
        lc   = 1 - std::exp (-2 * 3.14159265358979323846 * lpf / sr);
        ph = p.physics / 100.0;
        sg = p.sag / 100.0;
        w  = 2 * 3.14159265358979323846 * (2 + 6 * ph);
        zeta = 1 - 0.92 * ph;
        sa  = 1 - std::exp (-1 / (0.02 * sr));
        srl = 1 - std::exp (-1 / (0.25 * sr));
        slc = 1 - std::exp (-1 / (3.0 * sr));
        oa  = 1 - std::exp (-1 / (0.005 * sr));
        orl = 1 - std::exp (-1 / (0.08 * sr));

        tb = std::tanh (bias);
        nrm = 1 - tb * tb;

        // compensation bilinéaire
        const double mi = std::min (p.mood / 50.0, 1.999), gi = std::min (p.glue / 25.0, 3.999);
        const int i = (int) mi, j = (int) gi;
        const double fm = mi - i, fg = gi - j;
        const double a = CT[i][j] + (CT[i][j + 1] - CT[i][j]) * fg;
        const double b = CT[i + 1][j] + (CT[i + 1][j + 1] - CT[i + 1][j]) * fg;
        wg = std::pow (10.0, (a + (b - a) * fm) / 20.0);

        wet = p.mix / 100.0;
        og = std::pow (10.0, p.outDb / 20.0);
    }

    inline void processSample (float& l, float& r)
    {
        const double inL = l, inR = r;

        // Détecteur : surtout l'entrée (pompe), un peu la sortie (grain)
        const double idb = 20 * std::log10 (std::max (std::abs (inL), std::abs (inR)) + 1e-9);
        const double odb = 20 * std::log10 (std::max (std::abs (pL), std::abs (pR)) + 1e-9) + makeup;
        const double xdb = (1 - rip) * idb + rip * odb;

        // Condensateur : charge rapide, décharge en dB/s, ralentie par la saturation et la mémoire
        if (xdb > cdb)
            cdb += (xdb - cdb) * att;
        else
        {
            const double over = std::max (cdb - thr, 0.0);
            const double rate = rel / ((1 + satk * over / 10) * (1 + memk * mem));
            cdb = std::max (cdb - rate / sr, xdb);
        }
        const double gr = std::max (cdb - thr, 0.0) * slope;
        mem += memc * (std::min (gr / 20, 1.0) - mem);

        // Sag : quand on joue plus fort que la moyenne récente, le gain s'effondre
        const double sidb = std::max (idb, -60.0);
        senv += (sidb - senv) * (sidb > senv ? sa : srl);
        slong += slc * (sidb - slong);
        sagd = sg * std::clamp ((senv - slong) / 12 + 0.3, 0.0, 1.0);
        const double tgt = gr - 20 * std::log10 (1 - 0.6 * sagd);

        // Physics : ressort sur l'enveloppe (dépassement + oscillation)
        double ge;
        if (ph > 0)
        {
            const double acc = w * w * (tgt - sy) - 2 * zeta * w * sv;
            sv += acc / sr;
            sy += sv / sr;
            ge = std::max (sy, -6.0);
        }
        else
        {
            sy = tgt; sv = 0; ge = tgt;
        }

        const double gain = std::pow (10.0, (makeup - ge) / 20);
        double vL = sat (inL * gain);
        double vR = sat (inR * gain);
        pL = vL; pR = vR;

        // Sag : le signal s'essouffle (zone morte relative au niveau)
        if (sg > 0)
        {
            const double ov = std::max (std::abs (vL), std::abs (vR));
            oenv += (ov - oenv) * (ov > oenv ? oa : orl);
            const double dz = 0.3 * sagd * oenv;
            vL = std::copysign (std::max (std::abs (vL) - dz, 0.0), vL);
            vR = std::copysign (std::max (std::abs (vR) - dz, 0.0), vR);
        }

        // DC block + passe-bas
        const double yL = vL - dxL + 0.995 * dyL; dxL = vL; dyL = yL;
        const double yR = vR - dxR + 0.995 * dyR; dxR = vR; dyR = yR;
        lL += lc * (yL - lL);
        lR += lc * (yR - lR);

        // Crush qui respire avec la réduction de gain
        const double q = std::pow (2.0, std::max (bits - crush * std::min (gr / 24, 1.0), 3.0) - 1);
        const double sc = (1 - hi) + hi * drive * nrm;
        const double hvL = std::floor (lL * sc * q + 0.5) / (q * sc);
        const double hvR = std::floor (lR * sc * q + 0.5) / (q * sc);

        l = (float) (og * (wet * wg * hvL + (1 - wet) * inL));
        r = (float) (og * (wet * wg * hvR + (1 - wet) * inR));
        grMeter = std::max (ge, 0.0);
    }

    double getGainReductionDb() const { return grMeter; }

private:
    double sat (double v) const
    {
        const double x = std::clamp (drive * v + bias, -20.0, 20.0);
        return (std::tanh (x) - tb) / (drive * nrm);
    }

    double sr = 44100;
    Params current;

    double thr = -30, slope = 1, rel = 36, satk = 0, memk = 0, att = 0, memc = 0, lc = 1;
    double rip = 0, drive = 1, bias = 0, bits = 12, crush = 0, makeup = 0, tb = 0, nrm = 1;
    double hi = 0, wg = 1, wet = 1, og = 1;
    double ph = 0.3, sg = 0, w = 1, zeta = 1, sa = 0, srl = 0, slc = 0, oa = 0, orl = 0;

    double cdb = -120, mem = 0, pL = 0, pR = 0;
    double dxL = 0, dxR = 0, dyL = 0, dyR = 0, lL = 0, lR = 0;
    double sy = 0, sv = 0, senv = -60, slong = -60, oenv = 0, sagd = 0;
    double grMeter = 0;
};

} // namespace dviance
