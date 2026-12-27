#pragma once

#include <iosfwd>

namespace chess {

/// Speak the Universal Chess Interface, the protocol that chess GUIs use to run
/// engines, until "quit" or the end of the input. If the input ends during a search
/// that has a limit, the search is finished first, so commands can also be piped in:
///
///     printf 'position startpos\ngo depth 6\n' | chess-uci
void run_uci(std::istream& in, std::ostream& out);

}  // namespace chess
