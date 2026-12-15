#pragma once
// Кольори, шрифти та відступи інтерфейсу.
#include "canvas.hpp"

namespace aa {
namespace theme {

inline Color light = rgb(248, 247, 246);
inline Color ink = rgb(240, 239, 238);
inline Color surface = rgb(25, 25, 26);
inline Color panel = rgb(38, 23, 27);
inline Color red = rgb(220, 48, 65);
inline Color pink = rgb(55, 25, 31);
inline Color line = rgb(57, 54, 56);
inline Color muted = rgb(174, 169, 170);
inline Color placeholder = rgb(39, 39, 41);
inline Color onDark = rgb(210, 190, 193);
inline Color onDarkLine = rgb(255, 255, 255, 45);
inline Color bg = rgb(0, 0, 0);
inline Color stripe = rgb(32, 32, 34);
inline Color pinkLine = rgb(100, 42, 50);
inline Color alertBg = rgb(55, 39, 27);
inline Color alertLine = rgb(130, 90, 45);

inline bool darkMode = true;
inline void setDark(bool dark) {
 darkMode=dark;
 bg=dark?rgb(0,0,0):rgb(255,255,255); surface=dark?rgb(20,20,20):rgb(255,255,255);
 ink=dark?rgb(245,245,245):rgb(22,22,22); panel=dark?rgb(30,30,30):rgb(240,240,240);
 muted=dark?rgb(174,174,174):rgb(85,85,85); line=dark?rgb(65,65,65):rgb(210,210,210);
 pink=dark?rgb(55,25,31):rgb(255,232,236); placeholder=dark?rgb(39,39,39):rgb(235,235,235);
 stripe=dark?rgb(32,32,32):rgb(246,246,246); onDark=dark?rgb(210,210,210):rgb(65,65,65);
 onDarkLine=dark?rgb(255,255,255,45):rgb(0,0,0,45); pinkLine=dark?rgb(100,42,50):rgb(230,170,180);
 alertBg=dark?rgb(55,39,27):rgb(255,245,225); alertLine=dark?rgb(130,90,45):rgb(170,110,45);
}
constexpr float GAP = 18;

inline FontSpec sans(float s) { return {Face::Sans, s}; }
inline FontSpec sansB(float s) { return {Face::SansBold, s}; }
inline FontSpec serif(float s) { return {Face::Sans, s}; }
inline FontSpec serifB(float s) { return {Face::SansBold, s}; }

}  // namespace theme
}  // namespace aa