#import <UIKit/UIKit.h>

/* Black brushed background */
@interface FMBackgroundView : UIView
@end

/* Silver header bar with a centred title */
@interface FMHeaderView : UIView {
    NSString *title;
}
- (void)setTitle:(NSString *)t;
@end

/* Silver push button (custom drawn) */
@interface FMSilverButton : UIButton
+ (FMSilverButton *)buttonWithTitle:(NSString *)t frame:(CGRect)f;
@end

/* Digital LCD: frequency, signal bars, RDS lines, status */
@interface FMDisplayView : UIView {
    int frequencyKHz;
    int signalLevel;          /* 0..5, or -1 = unknown (never simulated) */
    BOOL favorite;
    BOOL tunerAvailable;
    NSString *rdsName, *rdsText, *statusText;
}
- (void)setFrequencyKHz:(int)k;
- (void)setSignalLevel:(int)l;
- (void)setFavorite:(BOOL)f;
- (void)setTunerAvailable:(BOOL)a;
- (void)setRDSName:(NSString *)n text:(NSString *)t;
- (void)setStatusText:(NSString *)s;
@end

@class FMTuningScaleView;
@protocol FMTuningScaleDelegate
- (void)tuningScale:(FMTuningScaleView *)scale didSelectFrequency:(int)khz;
@end

@interface FMTuningScaleView : UIView {
    int frequencyKHz;
    NSArray *favorites;
    id<FMTuningScaleDelegate> delegate;
}
- (void)setFrequencyKHz:(int)k;
- (void)setFavorites:(NSArray *)f;
- (void)setDelegate:(id<FMTuningScaleDelegate>)d;
@end

@class FMClickWheel;
@protocol FMClickWheelDelegate
- (void)clickWheel:(FMClickWheel *)w rotatedSteps:(int)steps;
- (void)clickWheelMenu:(FMClickWheel *)w;
- (void)clickWheelPrevious:(FMClickWheel *)w;
- (void)clickWheelNext:(FMClickWheel *)w;
- (void)clickWheelPlayPause:(FMClickWheel *)w;
- (void)clickWheelCenter:(FMClickWheel *)w;
@end

@interface FMClickWheel : UIView {
    id<FMClickWheelDelegate> delegate;
    double accumulated, lastAngle, travelled;
    BOOL tracking, onCenter;
    CGPoint startPoint;
}
- (void)setDelegate:(id<FMClickWheelDelegate>)d;
@end
