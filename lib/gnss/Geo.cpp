#include "Geo.h"

#include <math.h>

double distanceMetres(const GeoPoint& a, const GeoPoint& b) {
  const double kEarthRadius = 6371008.8;  // raggio medio, metri
  const double kToRadians = 3.14159265358979323846 / 180.0 / 1e7;
  const double latA = a.latE7 * kToRadians;
  const double latB = b.latE7 * kToRadians;
  const double sinLat = sin((latB - latA) / 2);
  const double sinLon = sin((static_cast<double>(b.lonE7) - a.lonE7) * kToRadians / 2);
  double h = sinLat * sinLat + cos(latA) * cos(latB) * sinLon * sinLon;
  if (h > 1) h = 1;
  return 2 * kEarthRadius * asin(sqrt(h));
}
