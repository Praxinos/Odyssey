// IDDN.FR.001.060015.015.S.X.2019.000.00000
// ODYSSEY is subject to copyright © laws and is the legal and intellectual property of Praxinos,Inc - Year of publishing 2026

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace Odyssey::TileCacheTests
{
/**
 * Runs the worker of the Odyssey.Imaging.TileCacheSession tests when the command line of this process holds
 * -OdysseyTileCacheWorkerRoot=: the worker starts a cache session under that root, publishes its cache file, then waits
 * to be killed by the test that started it.
 *
 * @return True when this process is a worker: the module must then start nothing else.
 */
bool RunWorkerIfRequested();
}

#endif // WITH_DEV_AUTOMATION_TESTS
