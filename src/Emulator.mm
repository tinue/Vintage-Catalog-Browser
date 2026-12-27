#include "Emulator.hpp"

#include <QPointer>

#import <AppKit/AppKit.h>

static NSString* const kId = @"ch.erzberger.CalcU1600Qt";

namespace {

class MacEmulator : public Emulator {
public:
    explicit MacEmulator(QObject* parent) : Emulator(parent) {
        NSNotificationCenter* center = NSWorkspace.sharedWorkspace.notificationCenter;
        for (NSNotificationName name in @[ NSWorkspaceDidLaunchApplicationNotification, NSWorkspaceDidTerminateApplicationNotification ]) {
            [observers_ addObject:[center addObserverForName:name object:nil queue:NSOperationQueue.mainQueue
                                                  usingBlock:^(NSNotification* n) {
                NSRunningApplication* app = n.userInfo[NSWorkspaceApplicationKey];
                if (![app.bundleIdentifier isEqualToString:kId]) return;
                running_ = [name isEqualToString:NSWorkspaceDidLaunchApplicationNotification] || find(app) != nil;
                emit changed();
            }]];
        }
        running_ = find(nil) != nil;
    }
    ~MacEmulator() override {
        for (id o in observers_) [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:o];
    }
    bool installed() const override { return place() != nil; }
    bool running() const override { return running_; }
    void open(const QString& preset) override {
        NSURL* app = place();
        if (!app) {
            emit failed("Calc-U-1600 is not installed.");
            return;
        }
        QPointer<MacEmulator> self(this);
        const QString file = preset;   // a block would keep the reference only, and it runs later
        [NSWorkspace.sharedWorkspace openURLs:@[ [NSURL fileURLWithPath:preset.toNSString()] ]
                         withApplicationAtURL:app
                                configuration:[NSWorkspaceOpenConfiguration configuration]
                            completionHandler:^(NSRunningApplication*, NSError* error) {
            const QString why = error ? QString::fromNSString(error.localizedDescription) : QString();
            const bool went = !error;
            dispatch_async(dispatch_get_main_queue(), ^{
                if (!self) return;
                if (went) emit self->opened(file);
                else emit self->failed(why);
            });
        }];
    }

private:
    // One that runs, other than `but`.
    static NSRunningApplication* find(NSRunningApplication* but) {
        for (NSRunningApplication* a in [NSRunningApplication runningApplicationsWithBundleIdentifier:kId])
            if (!a.terminated && ![a isEqual:but]) return a;
        return nil;
    }
    // The one that runs; else the installed one before a build of a developer.
    static NSURL* place() {
        if (NSRunningApplication* a = find(nil)) return a.bundleURL;
        NSArray<NSURL*>* all = [NSWorkspace.sharedWorkspace URLsForApplicationsWithBundleIdentifier:kId];
        for (NSURL* u in all)
            if ([u.path hasPrefix:@"/Applications/"] || [u.path hasPrefix:[NSHomeDirectory() stringByAppendingString:@"/Applications/"]]) return u;
        return all.firstObject;
    }
    NSMutableArray* observers_ = [NSMutableArray array];
    bool running_ = false;
};

}  // namespace

Emulator* Emulator::create(QObject* parent) { return new MacEmulator(parent); }
