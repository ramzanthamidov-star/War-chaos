// macOS keyboard-focus fix: a process that is not launched from a proper
// .app bundle — the launcher spawns the game binary directly — defaults to
// the prohibited activation policy, so its windows can receive mouse clicks
// but never become key. Text fields go dead while buttons appear to work.
// Declaring the regular policy and activating the application is the
// documented workaround for unbundled GUI processes.
#import <Cocoa/Cocoa.h>

extern "C" void MacForceActivation()
{
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp activateIgnoringOtherApps:YES];
}
