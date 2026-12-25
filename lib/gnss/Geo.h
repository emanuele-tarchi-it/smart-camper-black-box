#pragma once
#include <stdint.h>

// Coordinate in decimilionesimi di grado: circa 1 cm, senza virgola mobile.
struct GeoPoint {
  int32_t latE7;
  int32_t lonE7;
};

double distanceMetres(const GeoPoint& a, const GeoPoint& b);
