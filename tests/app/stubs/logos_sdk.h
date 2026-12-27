#pragma once
// Stand-in for the generated wrapper of the osm module (same signature).
#include <functional>
#include <QString>
struct Osm {
  void invokeOpJsonAsync(const QString &name, const QString &args, std::function<void(QString)> done);
};
struct LogosModules { Osm osm; };
