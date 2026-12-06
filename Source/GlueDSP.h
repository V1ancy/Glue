// Glue — moteur DSP v3 (identique au JSFX Glue.jsfx et à research/sim.py)
// Mood 0 = Clean (compresseur VCA propre), 50 = Found (Lost + Found), 100 = Bad Mood.
// Condensateur façon Level-Loc : charge rapide, décharge lente en dB/s, ralentie quand il
// sature et par une mémoire ; maintenue dans le silence (pas de souffle qui monte).
// Physics : ressort sur l'enveloppe. Sag : réservoir façon PowerSag (Airwindows, licence MIT). Spread : détecteurs
// gauche/droite indépendants et légèrement décalés. Limiteur de sortie discret.
// Aucune dépendance JUCE : testable en ligne de commande.
#pragma once
#include <cmath>
#include <algorithm>
#include <vector>

namespace dviance
{

class GlueDSP
{
public:
    struct Params
    {
        float glue = 50, grit = 0, mood = 50, tone = 50, mix = 100, outDb = 0;
        float physics = 30, sag = 0, spread = 70;
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        nwin = std::max (1, (int) (0.06 * sr));
        for (auto& b : sbuf) b.assign ((size_t) nwin, 0.0);
        reset();
        setParams (current);
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            cdb[c] = -120; mem[c] = 0; sy[c] = 0; sv[c] = 0; p[c] = 0;
            dx[c] = 0; dy[c] = 0; lp[c] = 0; pwI[c] = 0;
            cdbC[c] = -120; ps[c] = 0; grG[c] = 0; grC[c] = 0;
        }
        gsm[0] = gsm[1] = 0; sph = 0;
        for (int c = 0; c < 2; ++c) { ssum[c] = 0; limean[c] = 0; lmean[c] = 0; std::fill (sbuf[c].begin(), sbuf[c].end(), 0.0); }
        bpos = 0;
        senv = -60; slong = -60; oenv = 0; genv = -120; lenv = 0; lrms = 0;
        grMeter = 0;
    }

    void setParams (const Params& prm)
    {
        current = prm;
        static const double QF[14] = { -31.483, 0.658, 2.018, 36.168, 0.061, 0.316, 3.019, 0.293, 1.208, 0.023, 11.473, 0.53, 2121.074, 1.536 };
        static const double QB[14] = { -12.63, 0.979, 5.657, 55.117, 2.171, 1.504, 4.9, 0.454, 11.043, 0.009, 7.999, 5.355, 2259.905, 39.953 };
        // compensation de volume (dB) : mood {0,25,50,75,100} x glue {0,25,50,75,100}
        static const double CT[5][5] = { { 1.9, 7.8, 21.7, 22.4, 30.0 }, { 2.8, 8.3, 21.1, 21.4, 30.0 },
                                         { 3.0, 7.2, 12.7, 22.7, 30.0 }, { 1.8, 0.4, -1.3, 2.1, 6.6 },
                                         { 1.8, -0.8, 5.6, 7.9, 10.1 } };

        const double PI = 3.14159265358979323846;
        const double glue = prm.glue, mood = prm.mood;
        const double c = std::max (0.0, 1 - mood / 50);
        const double m = std::max (0.0, (mood - 50) / 50);
        const double g = glue / 100 - 0.5, k = prm.grit / 100.0, hi = std::max (g, 0.0) * 2;
        const double gf = std::pow (std::min (glue / 50, 1.0), 2.5);

        auto L = [m] (int i) { return QF[i] + (QB[i] - QF[i]) * m; };
        auto G = [m] (int i) { return QF[i] * std::pow (QB[i] / QF[i], m); };
        auto lerp = [] (double a, double b, double t) { return a + (b - a) * t; };
        auto lerpl = [] (double a, double b, double t) { return a * std::pow (b / a, t); };

        // chemin Glue (Found/Bad)
        const double thrG = L (0) - 40 * std::min (g, 0.0) - 10 * hi;
        const double slG = L (1) + (1.2 - L (1)) * hi;
        const double attG = G (2), relG = G (3) * (1 + hi);
        const double satG = L (4) * (1 - hi) + 0.5 * hi, memG = L (5) * (1 - hi) + 0.5 * hi, memsG = G (6);
        const double ripG = std::min (L (7) * gf * (1 + 0.3 * k), 0.6);   // propre au mode, Grit en ajoute
        const double drG = (1 + (G (8) - 1) * gf) * std::pow (2.0, 1.5 * std::max (g, 0.0));
        const double biasG = std::min (std::max (L (9), 0.03) * 2, 0.6) * gf;   // asymétrie propre au mode
        const double bitsG = 16 - (16 - L (10)) * gf;                          // Grit n'ajoute plus de bruit
        const double crG = L (11) * gf * (1 + 0.5 * hi);
        const double lpG = G (12), mkG = L (13) * gf;

        // chemin Clean (VCA). Glue = Dynamics : 0 -> 1:1, 25 -> 2:1, 50 -> limiteur feedback,
        // 75 -> feedforward, au-delà -> sag (les sons forts disparaissent)
        const double dyn = glue / 100, lo = std::min (dyn * 2, 1.0);
        const double ffm = std::clamp ((glue - 50) / 25, 0.0, 1.0), sgc = std::max ((glue - 75) / 25, 0.0);
        const double ripC = 1 - ffm;
        const double slC = (ffm <= 0 ? 9 * std::pow (lo, 3.2) : 1 / (1 - ripC + ripC / 9)) + 3 * std::pow (sgc, 1.5);
        const double thrC = -10 - 20 * lo;

        // Deux compresseurs séparés (Glue et Clean) dont les réductions de gain sont mélangées par Mood ;
        // seul le chemin audio (saturation, résolution, filtre, makeup) est interpolé.
        cm = c;
        thr = thrG; slope = slG; satk = satG; memk = memG; rip = ripG;
        const double attms = attG, rel = relG, mems = memsG;
        thrCc = thrC; slCc = slC; ripCc = ripC;
        drive = lerpl (drG, 0.3, c);
        bias = lerp (biasG, 0.0, c);
        bits = lerp (bitsG, 24.0, c);
        crush = lerp (crG, 0.0, c);
        const double lpf0 = lerpl (lpG, 18000.0, c);
        makeup = lerp (mkG, 0.0, c);
        hiE = hi * (1 - c);

        const double t = prm.tone / 100.0;
        double lpf = t < 0.5 ? lpf0 * std::pow (800.0 / lpf0, 1 - 2 * t) : lpf0 * std::pow (18000.0 / lpf0, 2 * t - 1);
        lpf = std::min (lpf, 0.45 * sr);

        ph = prm.physics / 100.0;
        sg = prm.sag / 100.0;
        sp = prm.spread / 100.0;
        const double sfreq = 2 + 6 * ph;
        zeta = 1 - 0.92 * ph;
        crest = lerp (18.0, 9.0, c);


        // Grit (pré) : saturation avant le compresseur ; douce et symétrique en Clean, asymétrique en Found/Bad
        kg = k;
        gdrv = 1 + 6 * std::pow (k, 1.5);
        const double gasym0 = 0.25 * k * (1 - c);
        gasym = gasym0;
        gtb = std::tanh (gasym);
        gnrm = gdrv * (1 - gtb * gtb);
        gk = c > 0 ? 1 - std::exp (-1 / (3.0 * c * 1e-3 * sr)) : 1.0;   // lissage du gain en Clean
        lmc = 1 - std::exp (-1 / (8.0 * sr));

        // compensation bilinéaire
        {
            const double mi = std::min (mood / 25, 3.999), gi = std::min (glue / 25, 3.999);
            const int i = (int) mi, j = (int) gi;
            const double fm = mi - i, fg = gi - j;
            const double a = CT[i][j] + (CT[i][j + 1] - CT[i][j]) * fg;
            const double b = CT[i + 1][j] + (CT[i + 1][j + 1] - CT[i + 1][j]) * fg;
            wg = std::pow (10.0, (a + (b - a) * fm + sg * 5.0) / 20);   // Sag compensé en volume
        }

        memc = 1 - std::exp (-1 / (mems * sr));
        lc = 1 - std::exp (-2 * PI * lpf / sr);
        tb = std::tanh (bias);
        nrm = 1 - tb * tb;
        sa = 1 - std::exp (-1 / (0.02 * sr));
        srl = 1 - std::exp (-1 / (0.25 * sr));
        slc = 1 - std::exp (-1 / (3.0 * sr));
        oa = 1 - std::exp (-1 / (0.005 * sr));
        orl = 1 - std::exp (-1 / (0.08 * sr));
        ga = 1 - std::exp (-1 / (0.001 * sr));
        grl = 1 - std::exp (-1 / (0.08 * sr));
        la = 1 - std::exp (-1 / (0.0002 * sr));
        lrl = 1 - std::exp (-1 / (0.06 * sr));
        lrm = 1 - std::exp (-1 / (0.3 * sr));
        dk = 1 - std::exp (-1 / (1.0e-3 * sr));   // détecteur Clean : RMS 1 ms

        const double fa[2] = { 1 - 0.1 * sp, 1 + 0.1 * sp };
        const double fr[2] = { 1 + 0.15 * sp, 1 - 0.15 * sp };
        const double fw[2] = { 1 + 0.12 * sp, 1 - 0.12 * sp };
        for (int ch = 0; ch < 2; ++ch)
        {
            att[ch] = 1 - std::exp (-1 / (attms * fa[ch] * 1e-3 * sr));
            rl[ch] = rel * fr[ch];
            attCc[ch] = 1 - std::exp (-1 / (1.0 * fa[ch] * 1e-3 * sr));
            rlCc[ch] = 30.0 * fr[ch];
            w[ch] = 2 * PI * sfreq * fw[ch];
        }

        wet = prm.mix / 100.0;
        og = std::pow (10.0, prm.outDb / 20.0);
    }

    inline void processSample (float& l, float& r)
    {
        double x[2] = { l, r };
        const double dry[2] = { l, r };
        if (kg > 0)
            for (int c = 0; c < 2; ++c)
                x[c] = (std::tanh (gdrv * x[c] + gasym) - gtb) / gnrm;
        double idbc[2], odbc[2], idbC[2] { -180, -180 }, odbS[2] { -180, -180 }, v[2], ge[2];
        for (int c = 0; c < 2; ++c)
        {
            idbc[c] = 10 * std::log10 (x[c] * x[c] + 1e-18);                 // détecteur Glue : instantané
            odbc[c] = 20 * std::log10 (std::abs (p[c]) + 1e-9) + makeup;
            if (cm > 0)
            {
                pwI[c] += dk * (x[c] * x[c] - pwI[c]);                        // détecteur Clean : RMS 1 ms
                idbC[c] = 10 * std::log10 (pwI[c] + 1e-18) + 3.0;
                odbS[c] = 20 * std::log10 (std::abs (ps[c]) + 1e-9) + makeup;  // boucle sur le signal sans ressort
            }
        }
        const double idb = std::max (idbc[0], idbc[1]), odb = std::max (odbc[0], odbc[1]);
        const double idbCm = std::max (idbC[0], idbC[1]), odbSm = std::max (odbS[0], odbS[1]);

        // enveloppe pour le maintien dans le silence
        genv += (idb - genv) * (idb > genv ? ga : grl);
        const double hold = std::clamp ((genv - hthr) / 10, 0.0, 1.0);

        for (int c = 0; c < 2; ++c)
        {
            if (cm < 1)   // compresseur Glue (Found / Bad Mood)
            {
                const double xi = (1 - sp) * idb + sp * idbc[c];
                const double xo = (1 - sp) * odb + sp * odbc[c];
                const double xdb = (1 - rip) * xi + rip * xo;
                if (xdb > cdb[c])
                    cdb[c] += (xdb - cdb[c]) * att[c];
                else
                {
                    const double over = std::max (cdb[c] - thr, 0.0);
                    const double rate = rl[c] / ((1 + satk * over / 10) * (1 + memk * mem[c])) * hold;
                    cdb[c] = std::max (cdb[c] - rate / sr, xdb);
                }
                grG[c] = std::min (std::max (cdb[c] - thr, 0.0) * slope, 60.0);
                mem[c] += memc * (std::min (grG[c] / 20, 1.0) - mem[c]);
            }
            if (cm > 0)   // compresseur Clean (VCA)
            {
                const double xi = (1 - sp) * idbCm + sp * idbC[c];
                const double xo = (1 - sp) * odbSm + sp * odbS[c];
                const double xdb = (1 - ripCc) * xi + ripCc * xo;
                if (xdb > cdbC[c])
                    cdbC[c] += (xdb - cdbC[c]) * attCc[c];
                else
                {
                    const double over = std::max (cdbC[c] - thrCc, 0.0);
                    const double rate = (rlCc[c] + over / 0.25) * hold;   // release exponentiel
                    cdbC[c] = std::max (cdbC[c] - rate / sr, xdb);
                }
                grC[c] = std::min (std::max (cdbC[c] - thrCc, 0.0) * slCc, 60.0);
            }
            const double gr = (1 - cm) * grG[c] + cm * grC[c];
            if (cm > 0)
            {
                const double xs2 = std::clamp (drive * x[c] * std::pow (10.0, (makeup - gr) / 20) + bias, -20.0, 20.0);
                ps[c] = (std::tanh (xs2) - tb) / (drive * nrm);
            }
            const double tgt = gr;
            double g2;
            if (ph > 0)
            {
                if (cm > 0 && tgt > sy[c])   // en Clean, le ressort suit les attaques et ne rebondit qu'au release
                {
                    sy[c] += cm * (tgt - sy[c]);
                    if (sv[c] < 0) sv[c] *= 1 - cm;
                }
                const double acc = w[c] * w[c] * (tgt - sy[c]) - 2 * zeta * w[c] * sv[c];
                sv[c] += acc / sr;
                sy[c] += sv[c] / sr;
                g2 = std::max (sy[c], -6.0);
            }
            else
            {
                sy[c] = tgt; sv[c] = 0; g2 = tgt;
            }
            gsm[c] += gk * (g2 - gsm[c]);   // lissage du gain (Clean)
            ge[c] = gsm[c];
            const double gain = std::pow (10.0, (makeup - ge[c]) / 20);
            const double xx = std::clamp (drive * x[c] * gain + bias, -20.0, 20.0);
            v[c] = (std::tanh (xx) - tb) / (drive * nrm);
            p[c] = v[c];
        }
        const double gmax = std::max (ge[0], ge[1]);

        // Sag façon PowerSag : réservoir sur fenêtre glissante. Plein, il épaissit la forme d'onde (sinus) ;
        // vidé par un jeu plus fort que la moyenne, il l'affame (1 - cos) et le volume s'effondre.
        if (sg > 0)
        {
            for (int c = 0; c < 2; ++c)
            {
                const double ai = std::abs (x[c]), av = std::abs (v[c]);
                ssum[c] += ai - sbuf[c][(size_t) bpos];
                sbuf[c][(size_t) bpos] = ai;
                limean[c] += lmc * (ai - limean[c]);
                lmean[c] += lmc * (av - lmean[c]);
                const double shortm = std::max (ssum[c], 0.0) / nwin;
                double ctrl = sg * shortm / (limean[c] + 1e-9);
                double clampg = 1.0;
                if (ctrl > 1.0) { clampg = std::max (1.0 - (ctrl - 1.0) * 1.5, 0.25); ctrl = 1.0; }
                const double thick = (1.0 - ctrl) * 2.0 - 1.0, o = std::abs (thick);
                const double scl = 3.0 * lmean[c] + 1e-9;
                const double b = std::min (av / scl, 1.57079633);
                const double shaped = (thick > 0 ? std::sin (b) : 1.0 - std::cos (b)) * scl;
                v[c] = (v[c] * (1 - o) + std::copysign (shaped, v[c]) * o) * clampg;
            }
            bpos = (bpos + 1) % nwin;
        }

        const double q = std::pow (2.0, std::max (bits - crush * std::min (gmax / 24, 1.0), 3.0) - 1);
        const double sc = (1 - hiE) + hiE * drive * nrm;
        double o[2];
        for (int c = 0; c < 2; ++c)
        {
            const double a = v[c] - dx[c] + 0.995 * dy[c];
            dx[c] = v[c]; dy[c] = a;
            lp[c] += lc * (a - lp[c]);
            o[c] = wg * std::floor (lp[c] * sc * q + 0.5) / (q * sc);
        }

        // Limiteur de sortie : plafond = niveau moyen + crest, jamais au-dessus de -0.5 dBFS
        const double pk = std::max (std::abs (o[0]), std::abs (o[1]));
        lrms += lrm * (pk * pk - lrms);
        const double ceil = std::max (std::min (std::sqrt (lrms) * std::pow (10.0, crest / 20), 0.94406087628), 1e-6);
        const double need = pk / ceil;
        lenv += (need - lenv) * (need > lenv ? la : lrl);
        const double lg = lenv > 1 ? 1 / lenv : 1.0;

        l = (float) (og * (wet * o[0] * lg + (1 - wet) * dry[0]));
        r = (float) (og * (wet * o[1] * lg + (1 - wet) * dry[1]));
        grMeter = std::max (gmax, 0.0);

        // sécurité : un NaN / inf venu d'un plugin en amont bloquerait le condensateur pour toujours.
        // On coupe l'échantillon et on repart à zéro.
        if (! std::isfinite (l) || ! std::isfinite (r) || ! std::isfinite (lenv + lrms + lp[0] + lp[1]))
        {
            reset();
            l = r = 0.0f;
        }
    }

    double getGainReductionDb() const { return grMeter; }

private:
    double sr = 44100;
    Params current;
    static constexpr double hthr = -55.0;

    double thr = -30, slope = 1, satk = 0, memk = 0, rip = 0, drive = 1, bias = 0, bits = 16, crush = 0;
    double makeup = 0, hiE = 0, ph = 0.3, sg = 0, sp = 0.7, zeta = 1, crest = 18, wg = 1, cm = 0, thrCc = -20, slCc = 1, ripCc = 1;
    double memc = 0, lc = 1, tb = 0, nrm = 1, sa = 0, srl = 0, slc = 0, oa = 0, orl = 0, ga = 0, grl = 0;
    double la = 0, lrl = 0, lrm = 0, dk = 1, wet = 1, og = 1;
    double att[2] {}, rl[2] {}, w[2] {}, attCc[2] {}, rlCc[2] {};
    double kg = 0, gdrv = 1, gasym = 0, gtb = 0, gnrm = 1, gk = 1, lmc = 0;
    std::vector<double> sbuf[2];
    double ssum[2] {}, limean[2] {}, lmean[2] {};
    int nwin = 1, bpos = 0;

    double cdb[2] { -120, -120 }, mem[2] {}, sy[2] {}, sv[2] {}, p[2] {};
    double dx[2] {}, dy[2] {}, lp[2] {}, pwI[2] {};
    double cdbC[2] { -120, -120 }, ps[2] {}, grG[2] {}, grC[2] {};
    double gsm[2] {}, sph = 0;
    double senv = -60, slong = -60, oenv = 0, genv = -120, lenv = 0, lrms = 0;
    double grMeter = 0;
};

} // namespace dviance
