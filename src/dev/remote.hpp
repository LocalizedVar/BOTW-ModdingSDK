#pragma once
// For testing with scripts, only in builds with -DMOD_DEV=1: "sd:/autopilot.txt" presses buttons and moves Link.
// Never give such a build to anyone.
namespace dev {
#if MOD_DEV
void StartRemote();
#else
inline void StartRemote() {}
#endif
}  // namespace dev
