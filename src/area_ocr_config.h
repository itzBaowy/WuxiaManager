#pragma once
namespace bhl::AreaOcrConfig {
// HUD label strip measured on 442b85214601, UI x1, in CSS pixels.
// Only exact "Khu <1..50>" text is accepted; vertical position is searched.
inline constexpr double CaptureZoom=2.0;
inline constexpr double RightMargin=18.5, StripWidth=56, TileHeight=23, Padding=8;
inline constexpr double MinY=.1, MaxY=.8;
inline constexpr unsigned MinAgreeingCrops=2;
}
