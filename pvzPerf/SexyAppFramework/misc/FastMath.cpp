#include "FastMath.h"
#include "FastMath.inl"

float FastSin(float theRadians)
{
    return FastMathDetail::SinPolynomial(FastMathDetail::ReduceRadians(theRadians));
}

float FastCos(float theRadians)
{
    return FastSin(theRadians + FastMathDetail::HalfPi);
}

void FastSinCos(float theRadians, float& sine, float& cosine)
{
    const float x = FastMathDetail::ReduceRadians(theRadians);
    sine = FastMathDetail::SinPolynomial(x);
    cosine = FastMathDetail::SinPolynomial(FastMathDetail::HalfPi - std::abs(x));
}
