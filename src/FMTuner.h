#import <Foundation/Foundation.h>

#define FM_HELPER_PATH @"/usr/libexec/fmradio3gs/fmradio-helper"
#define FM_REPORT_DIR  @"/var/mobile/Media/FMRadio3GS"

void FMTrace(const char *step);   /* launch breadcrumbs (src/main.m) */

/* Runs the privileged helper and returns its combined output. */
NSString *FMRunHelper(NSArray *args, int *exitCode);

/*
 * FMTuner models the FM receiver state. It reports ONLY what the hardware layer measured.
 * In version 0.1.0 no verified BCM4325 FM command exists, so `available` stays NO and every
 * hardware action fails with an explicit technical reason. The selected frequency is just the
 * position of the dial: it is never presented as a received station.
 */
@interface FMTuner : NSObject {
    int frequencyKHz;
    BOOL available;
    NSString *unavailableReason;
    int signalLevel;
    NSString *rdsName, *rdsText;
}
+ (FMTuner *)sharedTuner;
- (int)frequencyKHz;
- (void)setFrequencyKHz:(int)k;
- (BOOL)isAvailable;
- (NSString *)unavailableReason;
- (int)signalLevel;           /* -1: unknown */
- (NSString *)rdsName;
- (NSString *)rdsText;
- (BOOL)seekUp:(BOOL)up error:(NSString **)err;
- (BOOL)scanBandError:(NSString **)err;
- (BOOL)togglePowerError:(NSString **)err;
- (void)applyDiagnosticReport:(NSString *)helperOutput;
@end

/* Diagnostic report: helper output + checks only the app process can do (audio session). */
@interface FMDiagnostics : NSObject
+ (NSString *)runPassive;
+ (NSString *)runProbe:(NSArray *)helperArgs;   /* hci-probe / fm-probe / fm-tune, --confirm included by the caller */
+ (NSString *)bluetoothSectionOnMainThread;   /* private BluetoothManager: main thread only, on demand */
+ (NSDictionary *)verdictsFromReport:(NSString *)report;
+ (NSString *)saveReport:(NSString *)report;   /* returns path or nil */
@end
