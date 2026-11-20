#pragma once
#include "diagnostics/Console.h"
namespace launcher { int cs2Development(bool allowLoad,bool scanSignatures,flux::win::Logger&,Cancellation&,bool autoDiscoverOnMismatch=true); int probeCs2(flux::win::Logger&,Cancellation&,bool interactiveProbe=false); }
