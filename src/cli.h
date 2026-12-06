#pragma once

#include <QStringList>

// The commands that need no window: `swirl replay`, `swirl locate`,
// `swirl tail`, `swirl patterns`. Each prints plain text, or JSON with
// --json, and exits 0 on success or 1 with the reason on stderr.
namespace Cli {
bool handles(const QStringList &arguments);
int run(const QStringList &arguments);
QString usage();
}
