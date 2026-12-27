#include "Emulator.hpp"

#include <QPointer>

#import <AppKit/AppKit.h>

namespace {

NSString* idOf(Product p) { return p == Product::CalcU59 ? @"ch.erzberger.CalcU59Qt" : @"ch.erzberger.CalcU1600Qt"; }

class MacEmulator : public Emulator {
public:
    explicit MacEmulator(QObject* parent) : Emulator(parent) {
        NSNotificationCenter* center = NSWorkspace.sharedWorkspace.notificationCenter;
        for (NSNotificationName name in @[ NSWorkspaceDidLaunchApplicationNotification, NSWorkspaceDidTerminateApplicationNotification ]) {
            [observers_ addObject:[center addObserverForName:name object:nil queue:NSOperationQueue.mainQueue
                                                  usingBlock:^(NSNotification* n) {
                NSRunningApplication* app = n.userInfo[NSWorkspaceApplicationKey];
                for (const Product p : kProducts) {
                    if (![app.bundleIdentifier isEqualToString:idOf(p)]) continue;
                    running_[int(p)] = [name isEqualToString:NSWorkspaceDidLaunchApplicationNotification] || find(p, app) != nil;
                    emit changed();
                }
            }]];
        }
        for (const Product p : kProducts) running_[int(p)] = find(p, nil) != nil;
    }
    ~MacEmulator() override {
        for (id o in observers_) [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:o];
    }
    bool installed(Product p) const override { return place(p) != nil; }
    bool running(Product p) const override { return running_[int(p)]; }
    void open(Product p, const QString& preset) override {
        NSURL* app = place(p);
        if (!app) {
            emit failed(p, "It is not installed.");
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
                else emit self->failed(p, why);
            });
        }];
    }

private:
    // One that runs, other than `but`.
    static NSRunningApplication* find(Product p, NSRunningApplication* but) {
        for (NSRunningApplication* a in [NSRunningApplication runningApplicationsWithBundleIdentifier:idOf(p)])
            if (!a.terminated && ![a isEqual:but]) return a;
        return nil;
    }
    // The one that runs; else the installed one before a build of a developer.
    static NSURL* place(Product p) {
        if (NSRunningApplication* a = find(p, nil)) return a.bundleURL;
        NSArray<NSURL*>* all = [NSWorkspace.sharedWorkspace URLsForApplicationsWithBundleIdentifier:idOf(p)];
        for (NSURL* u in all)
            if ([u.path hasPrefix:@"/Applications/"] || [u.path hasPrefix:[NSHomeDirectory() stringByAppendingString:@"/Applications/"]]) return u;
        return all.firstObject;
    }
    NSMutableArray* observers_ = [NSMutableArray array];
    bool running_[std::size(kProducts)] = {};
};

}  // namespace

Emulator* Emulator::create(QObject* parent) { return new MacEmulator(parent); }
