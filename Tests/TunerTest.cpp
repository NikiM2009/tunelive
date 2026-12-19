#include "../Source/Tuner.h"
#include <cstdio>
static const double SR = 48000;
static std::vector<float> gen (int n, double (*fn)(double))
{ std::vector<float> y ((size_t) n); double ph = 0;
  for (int i = 0; i < n; ++i) { ph += 2 * M_PI * fn (i / SR) / SR; double v = 0; for (int h = 1; h <= 8; ++h) v += std::sin (h * ph) / h; y[(size_t) i] = (float) (v * .2); }
  return y; }
static double f0 (const float* x, int len)
{ double best = 0; int bt = 0; std::vector<double> r (800);
  for (int t = (int) (SR / 500); t <= (int) (SR / 150); ++t) { double s = 0; for (int i = 0; i + t < len - 1000; i += 2) s += (double) x[i] * x[i + t]; r[(size_t) t] = s; if (s > best) { best = s; bt = t; } }
  double a = r[(size_t) bt - 1], b = r[(size_t) bt], c = r[(size_t) bt + 1]; return SR / (bt + (a - c) / (2 * (a - 2 * b + c))); }
static void run (const char* name, double (*fn)(double), TunerParams p)
{ Tuner t; t.prepare (SR, 100); t.setParams (p);
  auto sig = gen ((int) SR * 3, fn); std::vector<float> out (sig.size());
  for (size_t i = 0; i + 128 <= sig.size(); i += 128) t.process (sig.data() + i, out.data() + i, 128, [] (const PitchFrame&) {});
  double f = f0 (out.data() + (size_t) (SR * 1.5), (int) SR);
  printf ("%-28s -> %.2f Hz (%.1f ct zu C4) Latenz %.1f ms\n", name, f, 1200 * std::log2 (f / 261.6256), t.latency() / SR * 1000); }
int main()
{ TunerParams p; int maj[] = {0,2,4,5,7,9,11}; for (int i = 0; i < 7; ++i) p.cls[(size_t) i] = maj[i]; p.nCls = 7; p.vib = 0;
  run ("268 Hz (+40ct) hart", [] (double) { return 268.0; }, p);
  run ("255 Hz (-44ct) hart", [] (double) { return 255.0; }, p);
  return 0; }
