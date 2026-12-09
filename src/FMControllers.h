#import <UIKit/UIKit.h>
#import <MessageUI/MessageUI.h>
#import "FMViews.h"

@class FMFavoritesController;
@protocol FMFavoritesDelegate
- (void)favoritesController:(FMFavoritesController *)c didChooseFrequency:(int)khz;
- (void)favoritesControllerDidFinish:(FMFavoritesController *)c;
@end

@interface FMFavoritesController : UITableViewController <UIAlertViewDelegate> {
    id<FMFavoritesDelegate> delegate;
}
- (void)setDelegate:(id<FMFavoritesDelegate>)d;
+ (NSArray *)favorites;
+ (BOOL)isFavorite:(int)khz;
+ (void)toggleFavorite:(int)khz;
@end

@interface FMDiagnosticController : UIViewController <UIAlertViewDelegate, UIActionSheetDelegate, MFMailComposeViewControllerDelegate> {
    UITextView *textView;
    NSArray *pendingArgs;     /* helper arguments of the probe awaiting confirmation */
    UIActivityIndicatorView *spinner;
    NSString *report;
    BOOL busy;
}
@end

@interface FMRadioViewController : UIViewController <FMClickWheelDelegate, FMTuningScaleDelegate, FMFavoritesDelegate> {
    FMDisplayView *display;
    FMTuningScaleView *scale;
    FMClickWheel *wheel;
}
- (void)refresh;
- (void)diagnosticFinished:(NSString *)report;
@end

@interface FMAppDelegate : NSObject <UIApplicationDelegate> {
    UIWindow *window;
    FMRadioViewController *radio;
}
@end
