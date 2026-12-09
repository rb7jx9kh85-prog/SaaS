#import "FMTuner.h"
#import <UIKit/UIKit.h>
#import <AudioToolbox/AudioToolbox.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <dlfcn.h>
#include <objc/message.h>
#include "../core/fm_band.h"

extern char **environ;

NSString *FMRunHelper(NSArray *args, int *exitCode) {
    int fds[2], status = 0;
    pid_t pid;
    posix_spawn_file_actions_t fa;
    char *argv[8];
    NSUInteger i, n = [args count];
    NSMutableData *out = [NSMutableData data];
    char buf[4096];
    ssize_t r;
    if (exitCode) *exitCode = -1;
    if (access([FM_HELPER_PATH fileSystemRepresentation], X_OK) != 0)
        return @"ERREUR: outil de diagnostic absent (" FM_HELPER_PATH "). Réinstallez le paquet.\n";
    if (n > 6) n = 6;
    argv[0] = (char *)[FM_HELPER_PATH fileSystemRepresentation];
    for (i = 0; i < n; i++) argv[i + 1] = (char *)[[args objectAtIndex:i] UTF8String];
    argv[n + 1] = NULL;
    if (pipe(fds) != 0) return @"ERREUR: pipe()\n";
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, fds[1], 1);
    posix_spawn_file_actions_adddup2(&fa, fds[1], 2);
    posix_spawn_file_actions_addclose(&fa, fds[0]);
    if (posix_spawn(&pid, argv[0], &fa, NULL, argv, environ) != 0) {
        posix_spawn_file_actions_destroy(&fa);
        close(fds[0]); close(fds[1]);
        return @"ERREUR: impossible de lancer l'outil de diagnostic\n";
    }
    posix_spawn_file_actions_destroy(&fa);
    close(fds[1]);
    while ((r = read(fds[0], buf, sizeof buf)) > 0) [out appendBytes:buf length:(NSUInteger)r];
    close(fds[0]);
    waitpid(pid, &status, 0);
    if (exitCode) *exitCode = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    {
        NSString *s = [[[NSString alloc] initWithData:out encoding:NSUTF8StringEncoding] autorelease];
        if (!s) s = [[[NSString alloc] initWithData:out encoding:NSISOLatin1StringEncoding] autorelease];
        return s ? s : @"";
    }
}

static FMTuner *gTuner = nil;

@implementation FMTuner
+ (FMTuner *)sharedTuner { if (!gTuner) gTuner = [[FMTuner alloc] init]; return gTuner; }

- (id)init {
    if ((self = [super init])) {
        NSNumber *last = [[NSUserDefaults standardUserDefaults] objectForKey:@"lastFrequency"];
        frequencyKHz = last ? fm_snap([last intValue]) : 87500;
        signalLevel = -1;
        unavailableReason = [@"Diagnostic en cours…" retain];
    }
    return self;
}
- (void)dealloc { [unavailableReason release]; [rdsName release]; [rdsText release]; [super dealloc]; }

- (int)frequencyKHz { return frequencyKHz; }
- (void)setFrequencyKHz:(int)k {
    frequencyKHz = fm_snap(k);
    [[NSUserDefaults standardUserDefaults] setObject:[NSNumber numberWithInt:frequencyKHz] forKey:@"lastFrequency"];
    /* No hardware tune: no verified command. Nothing is measured, so nothing is shown. */
}
- (BOOL)isAvailable { return available; }
- (NSString *)unavailableReason { return unavailableReason; }
- (int)signalLevel { return available ? signalLevel : -1; }
- (NSString *)rdsName { return available ? rdsName : nil; }
- (NSString *)rdsText { return available ? rdsText : nil; }

- (BOOL)failWith:(NSString **)err {
    if (err) *err = unavailableReason;
    return NO;
}
- (BOOL)seekUp:(BOOL)up error:(NSString **)err { return [self failWith:err]; }
- (BOOL)scanBandError:(NSString **)err { return [self failWith:err]; }
- (BOOL)togglePowerError:(NSString **)err { return [self failWith:err]; }

- (void)applyDiagnosticReport:(NSString *)report {
    NSDictionary *v = [FMDiagnostics verdictsFromReport:report];
    NSString *status = [v objectForKey:@"verdict.fm_status"];
    NSString *why = [v objectForKey:@"verdict.fm_functions"];
    available = NO;   /* only a verified driver could set this to YES */
    [unavailableReason release];
    if (!status)
        unavailableReason = [@"Outil de diagnostic indisponible: état du récepteur FM inconnu." retain];
    else
        unavailableReason = [(why ? why : @"Récepteur FM indisponible.") copy];
    [[NSNotificationCenter defaultCenter] postNotificationName:@"FMTunerChanged" object:self];
}
@end

/* ------------------------------------------------------------------ diagnostics */

static NSString *audioSection(void) {
    NSMutableString *s = [NSMutableString stringWithString:@"\n## Audio (session audio d'iPhone OS, lecture seule)\n"];
    OSStatus st = AudioSessionInitialize(NULL, NULL, NULL, NULL);
    CFStringRef route = NULL;
    UInt32 size = sizeof(route), input = 0;
    if (st != 0 && st != kAudioSessionAlreadyInitialized) {
        [s appendFormat:@"audio.session = échec d'initialisation (%d)\n", (int)st];
        return s;
    }
    if (AudioSessionGetProperty(kAudioSessionProperty_AudioRoute, &size, &route) == 0 && route) {
        [s appendFormat:@"audio.route = %@\n", (NSString *)route];
        CFRelease(route);
    } else {
        [s appendString:@"audio.route = inconnue\n"];
    }
    size = sizeof(input);
    if (AudioSessionGetProperty(kAudioSessionProperty_AudioInputAvailable, &size, &input) == 0)
        [s appendFormat:@"audio.input_available = %@\n", input ? @"oui" : @"non"];
    [s appendString:@"audio.fm_route = aucune route audio « FM » n'est exposée par iPhone OS; la sortie audio du "
                     "récepteur FM du BCM4325 n'est raccordée à aucune entrée connue du logiciel\n"];
    [s appendString:@"audio.background = iPhone OS 3 n'offre pas de multitâche aux applications tierces: "
                     "pas de lecture en arrière-plan sans audio FM réel (et sans extension type Backgrounder)\n"];
    return s;
}

static NSString *bluetoothSection(void) {
    NSMutableString *s = [NSMutableString stringWithString:@"\n## Bluetooth (BluetoothManager, introspection en lecture seule)\n"];
    Class c;
    id mgr;
    dlopen("/System/Library/PrivateFrameworks/BluetoothManager.framework/BluetoothManager", RTLD_LAZY);
    c = NSClassFromString(@"BluetoothManager");
    if (!c || ![c respondsToSelector:@selector(sharedInstance)]) {
        [s appendString:@"bt.manager = classe BluetoothManager absente\n"];
        return s;
    }
    mgr = ((id (*)(id, SEL))objc_msgSend)(c, @selector(sharedInstance));
    if (mgr && [mgr respondsToSelector:@selector(powered)]) {
        BOOL p = ((BOOL (*)(id, SEL))objc_msgSend)(mgr, @selector(powered));
        [s appendFormat:@"bt.powered = %@ (peut être « non » au tout premier appel)\n", p ? @"oui" : @"non"];
    } else {
        [s appendString:@"bt.powered = inconnu\n"];
    }
    return s;
}

@implementation FMDiagnostics
+ (NSString *)header {
    UIDevice *d = [UIDevice currentDevice];
    return [NSString stringWithFormat:@"FM Radio 3GS 0.1.1 — %@ %@ — %@\n", [d model], [d systemVersion], [NSDate date]];
}

+ (NSString *)runPassive {
    int code;
    NSString *helper = FMRunHelper([NSArray arrayWithObject:@"diag"], &code);
    return [NSString stringWithFormat:@"%@%@%@", [self header], helper, audioSection()];
}

+ (NSString *)bluetoothSectionOnMainThread { return bluetoothSection(); }

+ (NSString *)runHCIProbe {
    int code;
    NSString *helper = FMRunHelper([NSArray arrayWithObjects:@"hci-probe", @"--confirm", nil], &code);
    return [NSString stringWithFormat:@"%@%@\nprobe.exit = %d\n", [self header], helper, code];
}

+ (NSDictionary *)verdictsFromReport:(NSString *)report {
    NSMutableDictionary *d = [NSMutableDictionary dictionary];
    NSArray *lines = [report componentsSeparatedByString:@"\n"];
    NSUInteger i;
    for (i = 0; i < [lines count]; i++) {
        NSString *l = [lines objectAtIndex:i];
        NSRange r = [l rangeOfString:@" = "];
        if (r.location == NSNotFound) continue;
        if ([l hasPrefix:@"verdict."] || [l hasPrefix:@"audio."] || [l hasPrefix:@"probe.result"] || [l hasPrefix:@"bt."])
            [d setObject:[l substringFromIndex:r.location + 3] forKey:[l substringToIndex:r.location]];
    }
    return d;
}

+ (NSString *)saveReport:(NSString *)report {
    NSFileManager *fm = [NSFileManager defaultManager];
    NSString *path = [FM_REPORT_DIR stringByAppendingPathComponent:@"diagnostic.txt"];
    [fm createDirectoryAtPath:FM_REPORT_DIR withIntermediateDirectories:YES attributes:nil error:NULL];
    if ([report writeToFile:path atomically:YES encoding:NSUTF8StringEncoding error:NULL]) return path;
    return nil;
}
@end
