// Traite un fichier brut float32 stéréo entrelacé : dsp_test in.raw out.raw sr glue grit mood tone
#include "../Source/GlueDSP.h"
#include <cstdio>
#include <vector>
#include <cstdlib>
int main (int argc, char** argv)
{
    if (argc < 8) return 1;
    FILE* f = std::fopen (argv[1], "rb");
    std::vector<float> buf; float v;
    while (std::fread (&v, 4, 1, f) == 1) buf.push_back (v);
    std::fclose (f);
    dviance::GlueDSP dsp; dviance::GlueDSP::Params p;
    p.glue = std::atof (argv[4]); p.grit = std::atof (argv[5]); p.mood = std::atof (argv[6]); p.tone = std::atof (argv[7]);
    dsp.prepare (std::atof (argv[3])); dsp.setParams (p);
    for (size_t i = 0; i + 1 < buf.size(); i += 2) dsp.processSample (buf[i], buf[i + 1]);
    f = std::fopen (argv[2], "wb"); std::fwrite (buf.data(), 4, buf.size(), f); std::fclose (f);
}
