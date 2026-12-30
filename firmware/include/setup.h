#pragma once

#include "board/board_selection.h"
#include "provider/departure_provider.h"
#include "provider/setup_lookups.h"
#include "view/touchscreen/touchscreen_board_view.h"

// Each build links exactly one implementation of each, picked by scripts/select_modules.py.
// See docs/adr/0003-compile-time-view-and-provider-selection.md.

// Initialises the display and touch hardware and returns the view drawing on it. It is the
// touchscreen's, which the setup screens go with.
TouchscreenBoardView& setupBoardView();

// Returns the provider for selection's Station and Route Directions.
DepartureProvider& setupDepartureProvider(const BoardSelection& selection);

// The same provider's lookups for the setup screens.
SetupLookups& setupLookups();
