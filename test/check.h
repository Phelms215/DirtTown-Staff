#pragma once
#include <cmath>
#include <cstdio>
#include <cstdlib>
inline int bad = 0, good = 0;
#define CHECK(x) do { if (x) good++; else { bad++; printf("%s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)
#define NEAR(a, b, e) do { const double a_ = (a), b_ = (b); if (std::fabs(a_ - b_) <= (e)) good++; else { bad++; printf("%s:%d: %s is %g, not %g\n", __FILE__, __LINE__, #a, a_, b_); } } while (0)
inline int Done() { printf("%d checks, %d wrong\n", good + bad, bad); return bad ? 1 : 0; }
