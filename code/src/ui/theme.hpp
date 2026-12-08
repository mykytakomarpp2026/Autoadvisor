#pragma once
// Палітра й шрифти з макета Figma (бордовий / червоний / рожевий).
#include "canvas.hpp"

namespace aa {
namespace theme {

inline const Color maroon = rgb(0x58, 0x00, 0x00);
inline const Color red = rgb(0xb3, 0x00, 0x00);
inline const Color pink = rgb(0xfd, 0xe3, 0xe3);
inline const Color pinkLine = rgb(0xf4, 0xcc, 0xcc);
inline const Color bg = rgb(0xf3, 0xf1, 0xf1);
inline const Color line = rgb(0xec, 0xdc, 0xdc);
inline const Color muted = rgb(0x7d, 0x6d, 0x6d);
inline const Color white = rgb(255, 255, 255);
inline const Color onDark = rgb(0xf3, 0xd6, 0xd6);   // другорядний текст на бордовому
inline const Color onDarkLine = rgb(0x7a, 0x2a, 0x2a);
inline const Color stripe = rgb(0xf8, 0xf6, 0xf6);
inline const Color placeholder = rgb(0xd9, 0xd2, 0xd2);
inline const Color alertBg = rgb(0xff, 0xf3, 0xf3);
inline const Color alertLine = rgb(0xe9, 0xb3, 0xb3);

inline FontSpec sans(float s) { return {Face::Sans, s}; }
inline FontSpec sansB(float s) { return {Face::SansBold, s}; }
inline FontSpec serif(float s) { return {Face::Serif, s}; }
inline FontSpec serifB(float s) { return {Face::SerifBold, s}; }

}  // namespace theme
}  // namespace aa
