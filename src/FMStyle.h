#import <UIKit/UIKit.h>

/* Shared drawing helpers for the black & silver look. iPhone OS 3.0 APIs only. */
void FMAddRoundedRect(CGContextRef ctx, CGRect r, CGFloat radius);
void FMFillVerticalGradient(CGContextRef ctx, CGRect r, CGFloat top, CGFloat bottom, CGFloat alpha);
void FMFillVerticalGradientRGB(CGContextRef ctx, CGRect r, const CGFloat topRGBA[4], const CGFloat bottomRGBA[4]);
void FMDrawText(NSString *s, CGRect r, UIFont *f, int alignment /* 0 left 1 center 2 right */);
void FMDrawSevenSegmentString(CGContextRef ctx, NSString *s, CGRect r, UIColor *lit, UIColor *ghost);
