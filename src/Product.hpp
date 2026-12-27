// The emulators, each a program of its own.
#pragma once

#include <QString>

enum class Product { CalcU1600, CalcU59 };
inline constexpr Product kProducts[] = {Product::CalcU1600, Product::CalcU59};
inline QString nameOf(Product p) { return p == Product::CalcU59 ? "Calc-U-59" : "Calc-U-1600"; }
