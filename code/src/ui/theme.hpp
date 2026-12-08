#pragma once
// Кольори, шрифти та відступи інтерфейсу.
#include "canvas.hpp"

namespace aa {
namespace theme {

inline const Color white = rgb(255, 255, 255);
inline const Color red = rgb(200, 40, 50);
inline const Color maroon = rgb(70, 20, 28);
inline const Color pink = rgb(253, 232, 232);
inline const Color line = rgb(232, 220, 220);
inline const Color muted = rgb(130, 112, 114);
inline const Color placeholder = rgb(240, 233, 233);
inline const Color onDark = rgb(236, 214, 216);
inline const Color onDarkLine = rgb(255, 255, 255, 45);
inline const Color bg = rgb(250, 246, 246);
inline const Color stripe = rgb(250, 244, 244);
inline const Color pinkLine = rgb(244, 204, 206);
inline const Color alertBg = rgb(255, 244, 224);
inline const Color alertLine = rgb(238, 200, 130);

constexpr float GAP = 18;

inline FontSpec sans(float s) { return {Face::Sans, s}; }
inline FontSpec sansB(float s) { return {Face::SansBold, s}; }
inline FontSpec serif(float s) { return {Face::Serif, s}; }
inline FontSpec serifB(float s) { return {Face::SerifBold, s}; }

}  // namespace theme
}  // namespace aa