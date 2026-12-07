#pragma once

/*
 * Default version for local builds.  The release workflow overwrites this
 * file with the Git tag before compiling, so a released binary can always be
 * traced back to a commit.
 */
#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif
