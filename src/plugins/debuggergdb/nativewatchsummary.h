/*
 * This file is part of the Code::Blocks IDE and licensed under the GNU General Public License, version 3
 * http://www.gnu.org/licenses/gpl-3.0.html
 *
 * Native semantic watch summaries over already-parsed GDBWatch trees.
 * std::string and std::vector (primitive elements) for Apple libc++ and
 * MinGW libstdc++, with no GDB/Python dependency; user-defined element
 * types in locals may use a supplemental GDB .size() fetch (see gdb_commands.h).
 */

#ifndef NATIVEWATCHSUMMARY_H
#define NATIVEWATCHSUMMARY_H

#include "debugger_defs.h"

/** Try to set a semantic value on an already-parsed watch and on every
 *  descendant. A summary that matches the raw length replaces the previous
 *  value, including a longer one left from the last stop. Children are still
 *  visited. Returns true if any summary was applied. Children are never removed. */
bool TryNativeWatchSummary(cb::shared_ptr<GDBWatch> watch);

/** libc++ / libstdc++ vector layout without a known element size; caller may
 *  queue GdbCmd_LocalVectorSize after TryNativeWatchSummary. */
bool WantGdbVectorElementCount(cb::shared_ptr<GDBWatch> watch);

/** True when the value cell still shows a raw GDB aggregate (not a summary). */
bool IsWatchValueStillRawGdbAggregate(cb::shared_ptr<GDBWatch> watch);

/** Parse leading decimal from a GDB scalar line. */
bool ParseGdbLeadingInteger(const wxString &raw, unsigned long long &out);

/** Apply a `.size()` result to the watch value cell (includes element type when known). */
void SetGdbVectorElementCountSummary(cb::shared_ptr<GDBWatch> watch, unsigned long long elementCount);

/** True when `whatis` should run before `.size()` so the element type is known. */
bool VectorWatchNeedsWhatisForSummary(cb::shared_ptr<GDBWatch> watch);

/** GDB `whatis` on vector[i] sometimes returns the container; use the element type. */
wxString RefineWhatisForIndexedExpression(const wxString &symbol, const wxString &whatisType);

#endif // NATIVEWATCHSUMMARY_H
