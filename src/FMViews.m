#import "FMViews.h"
#import "FMStyle.h"
#include <math.h>
#include "../core/fm_band.h"

/* ------------------------------------------------------------------ background */
@implementation FMBackgroundView
- (id)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) self.opaque = YES;
    return self;
}
- (void)drawRect:(CGRect)rect {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    CGRect b = self.bounds;
    int y;
    FMFillVerticalGradient(ctx, b, 0.16f, 0.02f, 1.0f);
    /* subtle horizontal brushing */
    for (y = 0; y < (int)b.size.height; y += 2) {
        CGContextSetRGBFillColor(ctx, 1, 1, 1, (y % 6 == 0) ? 0.025f : 0.01f);
        CGContextFillRect(ctx, CGRectMake(0, y, b.size.width, 1));
    }
}
@end

/* ------------------------------------------------------------------ header */
@implementation FMHeaderView
- (void)setTitle:(NSString *)t { [title release]; title = [t copy]; [self setNeedsDisplay]; }
- (void)dealloc { [title release]; [super dealloc]; }
- (void)drawRect:(CGRect)rect {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    CGRect b = self.bounds;
    FMFillVerticalGradient(ctx, b, 0.93f, 0.62f, 1.0f);
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 0.8f);
    CGContextFillRect(ctx, CGRectMake(0, 0, b.size.width, 1));
    CGContextSetRGBFillColor(ctx, 0.25f, 0.25f, 0.25f, 1);
    CGContextFillRect(ctx, CGRectMake(0, b.size.height - 1, b.size.width, 1));
    if (title) {
        CGContextSetRGBFillColor(ctx, 1, 1, 1, 0.7f);
        FMDrawText(title, CGRectMake(80, 11, b.size.width - 160, 24), [UIFont boldSystemFontOfSize:19], 1);
        CGContextSetRGBFillColor(ctx, 0.15f, 0.15f, 0.17f, 1);
        FMDrawText(title, CGRectMake(80, 10, b.size.width - 160, 24), [UIFont boldSystemFontOfSize:19], 1);
    }
}
@end

/* ------------------------------------------------------------------ silver button */
@implementation FMSilverButton
+ (FMSilverButton *)buttonWithTitle:(NSString *)t frame:(CGRect)f {
    FMSilverButton *b = [[[FMSilverButton alloc] initWithFrame:f] autorelease];
    [b setTitle:t forState:UIControlStateNormal];
    [b setTitleColor:[UIColor colorWithWhite:0.12f alpha:1] forState:UIControlStateNormal];
    [b setTitleColor:[UIColor colorWithWhite:0.4f alpha:1] forState:UIControlStateHighlighted];
    [b setTitleShadowColor:[UIColor colorWithWhite:1 alpha:0.7f] forState:UIControlStateNormal];
    b.titleLabel.font = [UIFont boldSystemFontOfSize:13];
    b.titleLabel.shadowOffset = CGSizeMake(0, 1);
    b.backgroundColor = [UIColor clearColor];
    return b;
}
- (void)setHighlighted:(BOOL)h { [super setHighlighted:h]; [self setNeedsDisplay]; }
- (void)drawRect:(CGRect)rect {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    CGRect b = CGRectInset(self.bounds, 1, 1);
    CGContextSaveGState(ctx);
    FMAddRoundedRect(ctx, b, 6);
    CGContextClip(ctx);
    if (self.highlighted) FMFillVerticalGradient(ctx, b, 0.62f, 0.85f, 1);
    else FMFillVerticalGradient(ctx, b, 0.97f, 0.66f, 1);
    CGContextRestoreGState(ctx);
    FMAddRoundedRect(ctx, b, 6);
    CGContextSetRGBStrokeColor(ctx, 0.2f, 0.2f, 0.2f, 1);
    CGContextSetLineWidth(ctx, 1);
    CGContextStrokePath(ctx);
}
@end

/* ------------------------------------------------------------------ LCD display */
@implementation FMDisplayView
- (id)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        self.backgroundColor = [UIColor clearColor];
        frequencyKHz = 87500;
        signalLevel = -1;
    }
    return self;
}
- (void)dealloc { [rdsName release]; [rdsText release]; [statusText release]; [super dealloc]; }
- (void)setFrequencyKHz:(int)k { frequencyKHz = k; [self setNeedsDisplay]; }
- (void)setSignalLevel:(int)l { signalLevel = l; [self setNeedsDisplay]; }
- (void)setFavorite:(BOOL)f { favorite = f; [self setNeedsDisplay]; }
- (void)setTunerAvailable:(BOOL)a { tunerAvailable = a; [self setNeedsDisplay]; }
- (void)setRDSName:(NSString *)n text:(NSString *)t {
    [rdsName release]; rdsName = [n copy];
    [rdsText release]; rdsText = [t copy];
    [self setNeedsDisplay];
}
- (void)setStatusText:(NSString *)s { [statusText release]; statusText = [s copy]; [self setNeedsDisplay]; }

- (void)drawRect:(CGRect)rect {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    CGRect b = CGRectInset(self.bounds, 2, 2);
    CGFloat topA[4] = { 0.10f, 0.12f, 0.15f, 1 }, botA[4] = { 0.01f, 0.02f, 0.03f, 1 };
    UIColor *lit = [UIColor colorWithRed:0.80f green:0.92f blue:1.0f alpha:1];
    UIColor *ghost = [UIColor colorWithRed:0.5f green:0.6f blue:0.7f alpha:0.08f];
    char buf[16];
    int i;

    /* bezel */
    FMAddRoundedRect(ctx, self.bounds, 12);
    CGContextSaveGState(ctx); CGContextClip(ctx);
    FMFillVerticalGradient(ctx, self.bounds, 0.85f, 0.45f, 1);
    CGContextRestoreGState(ctx);
    /* glass */
    FMAddRoundedRect(ctx, CGRectInset(b, 3, 3), 9);
    CGContextSaveGState(ctx); CGContextClip(ctx);
    FMFillVerticalGradientRGB(ctx, b, topA, botA);
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 0.05f);   /* glare */
    CGContextFillEllipseInRect(ctx, CGRectMake(-60, -b.size.height * 0.9f, b.size.width + 120, b.size.height * 1.35f));
    CGContextRestoreGState(ctx);

    /* top row: FM, favourite star, signal bars */
    CGContextSetFillColorWithColor(ctx, lit.CGColor);
    FMDrawText(@"FM", CGRectMake(18, 12, 40, 16), [UIFont boldSystemFontOfSize:13], 0);
    if (favorite) FMDrawText(@"★", CGRectMake(50, 10, 20, 18), [UIFont systemFontOfSize:15], 0);
    for (i = 0; i < 5; i++) {
        CGFloat h = 4 + i * 3.0f;
        CGRect bar = CGRectMake(b.size.width - 62 + i * 9, 26 - h, 6, h);
        if (signalLevel > i) { CGContextSetFillColorWithColor(ctx, lit.CGColor); CGContextFillRect(ctx, bar); }
        else { CGContextSetStrokeColorWithColor(ctx, [lit colorWithAlphaComponent:0.35f].CGColor); CGContextStrokeRect(ctx, CGRectInset(bar, 0.5f, 0.5f)); }
    }
    if (signalLevel < 0) {
        CGContextSetFillColorWithColor(ctx, [lit colorWithAlphaComponent:0.5f].CGColor);
        FMDrawText(@"--", CGRectMake(b.size.width - 92, 13, 26, 14), [UIFont boldSystemFontOfSize:11], 2);
    }

    /* frequency */
    fm_format(frequencyKHz, buf, sizeof buf);
    FMDrawSevenSegmentString(ctx, [NSString stringWithUTF8String:buf], CGRectMake(20, 34, b.size.width - 92, 58), lit, ghost);
    CGContextSetFillColorWithColor(ctx, lit.CGColor);
    FMDrawText(@"MHz", CGRectMake(b.size.width - 62, 74, 52, 18), [UIFont boldSystemFontOfSize:15], 0);

    /* RDS */
    if ([rdsName length]) {
        FMDrawText(rdsName, CGRectMake(14, 100, b.size.width - 24, 22), [UIFont boldSystemFontOfSize:18], 1);
    } else {
        CGContextSetFillColorWithColor(ctx, [lit colorWithAlphaComponent:0.35f].CGColor);
        FMDrawText(@"RDS —", CGRectMake(14, 102, b.size.width - 24, 20), [UIFont boldSystemFontOfSize:14], 1);
    }
    CGContextSetFillColorWithColor(ctx, [lit colorWithAlphaComponent:0.8f].CGColor);
    if ([rdsText length]) FMDrawText(rdsText, CGRectMake(14, 122, b.size.width - 24, 16), [UIFont systemFontOfSize:12], 1);

    /* status */
    if ([statusText length]) {
        if (tunerAvailable) CGContextSetFillColorWithColor(ctx, lit.CGColor);
        else CGContextSetRGBFillColor(ctx, 1.0f, 0.68f, 0.18f, 1);
        FMDrawText(statusText, CGRectMake(10, b.size.height - 18, b.size.width - 16, 15), [UIFont boldSystemFontOfSize:11], 1);
    }
}
@end

/* ------------------------------------------------------------------ tuning scale */
@implementation FMTuningScaleView
- (id)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) { self.backgroundColor = [UIColor clearColor]; frequencyKHz = 87500; }
    return self;
}
- (void)dealloc { [favorites release]; [super dealloc]; }
- (void)setDelegate:(id<FMTuningScaleDelegate>)d { delegate = d; }
- (void)setFrequencyKHz:(int)k { frequencyKHz = k; [self setNeedsDisplay]; }
- (void)setFavorites:(NSArray *)f { [favorites release]; favorites = [f copy]; [self setNeedsDisplay]; }

- (CGFloat)xForKHz:(int)k { return 14 + (CGFloat)fm_fraction(k) * (self.bounds.size.width - 28); }

- (void)drawRect:(CGRect)rect {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    CGRect b = self.bounds;
    int k;
    NSUInteger i;
    FMAddRoundedRect(ctx, CGRectInset(b, 1, 1), 6);
    CGContextSaveGState(ctx); CGContextClip(ctx);
    FMFillVerticalGradient(ctx, b, 0.05f, 0.14f, 1);
    CGContextRestoreGState(ctx);
    FMAddRoundedRect(ctx, CGRectInset(b, 1, 1), 6);
    CGContextSetRGBStrokeColor(ctx, 0.55f, 0.55f, 0.58f, 1);
    CGContextStrokePath(ctx);
    for (k = 87500; k <= 108000; k += 500) {
        CGFloat x = [self xForKHz:k];
        BOOL major = (k % 4000 == 0), mid = (k % 1000 == 0);
        CGFloat h = major ? 16 : (mid ? 10 : 5);
        CGContextSetRGBFillColor(ctx, 0.85f, 0.85f, 0.88f, major ? 1.0f : 0.6f);
        CGContextFillRect(ctx, CGRectMake(x - 0.5f, 6, 1, h));
        if (major) FMDrawText([NSString stringWithFormat:@"%d", k / 1000], CGRectMake(x - 15, 24, 30, 14), [UIFont systemFontOfSize:10], 1);
    }
    CGContextSetRGBFillColor(ctx, 1.0f, 0.75f, 0.2f, 0.9f);
    for (i = 0; i < [favorites count]; i++) {
        CGFloat x = [self xForKHz:[[favorites objectAtIndex:i] intValue]];
        CGContextFillEllipseInRect(ctx, CGRectMake(x - 2, b.size.height - 9, 4, 4));
    }
    {   /* needle */
        CGFloat x = [self xForKHz:frequencyKHz];
        CGContextSetRGBFillColor(ctx, 1.0f, 0.15f, 0.1f, 1);
        CGContextFillRect(ctx, CGRectMake(x - 1, 3, 2, b.size.height - 6));
    }
}

- (void)trackTouch:(NSSet *)touches {
    CGPoint p = [[touches anyObject] locationInView:self];
    double f = (p.x - 14) / (self.bounds.size.width - 28);
    int k = fm_from_fraction(f);
    if (k != frequencyKHz) [delegate tuningScale:self didSelectFrequency:k];
}
- (void)touchesBegan:(NSSet *)t withEvent:(UIEvent *)e { [self trackTouch:t]; }
- (void)touchesMoved:(NSSet *)t withEvent:(UIEvent *)e { [self trackTouch:t]; }
@end

/* ------------------------------------------------------------------ click wheel */
#define WHEEL_DEG_PER_STEP 15.0

@implementation FMClickWheel
- (id)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) { self.backgroundColor = [UIColor clearColor]; self.multipleTouchEnabled = NO; }
    return self;
}
- (void)setDelegate:(id<FMClickWheelDelegate>)d { delegate = d; }
- (CGFloat)outerRadius { return MIN(self.bounds.size.width, self.bounds.size.height) / 2 - 2; }
- (CGFloat)innerRadius { return [self outerRadius] * 0.36f; }
- (CGPoint)centre { return CGPointMake(self.bounds.size.width / 2, self.bounds.size.height / 2); }

static void radial(CGContextRef ctx, CGPoint c, CGFloat r, CGFloat inner, CGFloat outer) {
    CGFloat comps[8] = { inner, inner, inner, 1, outer, outer, outer, 1 };
    CGFloat locs[2] = { 0, 1 };
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGGradientRef g = CGGradientCreateWithColorComponents(cs, comps, locs, 2);
    CGContextDrawRadialGradient(ctx, g, CGPointMake(c.x, c.y - r * 0.35f), 0, c, r, 0);
    CGGradientRelease(g);
    CGColorSpaceRelease(cs);
}

static void triangle(CGContextRef ctx, CGFloat x, CGFloat y, CGFloat s, int dir) {
    CGContextMoveToPoint(ctx, x + (dir > 0 ? s : 0), y);
    CGContextAddLineToPoint(ctx, x + (dir > 0 ? 0 : s), y - s * 0.6f);
    CGContextAddLineToPoint(ctx, x + (dir > 0 ? 0 : s), y + s * 0.6f);
    CGContextClosePath(ctx);
    CGContextFillPath(ctx);
}

- (void)drawRect:(CGRect)rect {
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    CGPoint c = [self centre];
    CGFloat R = [self outerRadius], r = [self innerRadius];
    CGRect outer = CGRectMake(c.x - R, c.y - R, 2 * R, 2 * R), inner = CGRectMake(c.x - r, c.y - r, 2 * r, 2 * r);
    /* ring */
    CGContextSaveGState(ctx);
    CGContextAddEllipseInRect(ctx, outer); CGContextClip(ctx);
    radial(ctx, c, R, 0.96f, 0.70f);
    CGContextRestoreGState(ctx);
    CGContextSetRGBStrokeColor(ctx, 0.3f, 0.3f, 0.32f, 1); CGContextSetLineWidth(ctx, 1.5f);
    CGContextStrokeEllipseInRect(ctx, outer);
    /* labels */
    CGContextSetRGBFillColor(ctx, 0.42f, 0.42f, 0.45f, 1);
    FMDrawText(@"FAVORIS", CGRectMake(c.x - 40, c.y - R + 10, 80, 14), [UIFont boldSystemFontOfSize:11], 1);
    triangle(ctx, c.x - R + 12, c.y, 8, -1); triangle(ctx, c.x - R + 19, c.y, 8, -1);
    triangle(ctx, c.x + R - 20, c.y, 8, 1);  triangle(ctx, c.x + R - 27, c.y, 8, 1);
    triangle(ctx, c.x - 10, c.y + R - 18, 8, 1);
    CGContextFillRect(ctx, CGRectMake(c.x + 1, c.y + R - 23, 3, 10));
    CGContextFillRect(ctx, CGRectMake(c.x + 6, c.y + R - 23, 3, 10));
    /* centre button */
    CGContextSaveGState(ctx);
    CGContextAddEllipseInRect(ctx, inner); CGContextClip(ctx);
    radial(ctx, c, r, onCenter ? 0.70f : 0.98f, onCenter ? 0.80f : 0.78f);
    CGContextRestoreGState(ctx);
    CGContextSetRGBStrokeColor(ctx, 0.45f, 0.45f, 0.48f, 1); CGContextSetLineWidth(ctx, 1);
    CGContextStrokeEllipseInRect(ctx, inner);
    CGContextSetRGBFillColor(ctx, 0.55f, 0.55f, 0.58f, 1);
    FMDrawText(@"★", CGRectMake(c.x - 12, c.y - 11, 24, 22), [UIFont systemFontOfSize:18], 1);
}

- (double)angleOf:(CGPoint)p { CGPoint c = [self centre]; return atan2(p.y - c.y, p.x - c.x) * 180.0 / M_PI; }
- (CGFloat)distanceOf:(CGPoint)p { CGPoint c = [self centre]; return (CGFloat)hypot(p.x - c.x, p.y - c.y); }

- (void)touchesBegan:(NSSet *)touches withEvent:(UIEvent *)e {
    CGPoint p = [[touches anyObject] locationInView:self];
    CGFloat d = [self distanceOf:p];
    startPoint = p; travelled = 0; accumulated = 0;
    onCenter = d < [self innerRadius];
    tracking = !onCenter && d <= [self outerRadius] + 10;
    lastAngle = [self angleOf:p];
    if (onCenter) [self setNeedsDisplay];
}

- (void)touchesMoved:(NSSet *)touches withEvent:(UIEvent *)e {
    CGPoint p = [[touches anyObject] locationInView:self];
    double a, delta;
    int steps;
    if (!tracking) return;
    a = [self angleOf:p];
    delta = a - lastAngle;
    if (delta > 180) delta -= 360;
    if (delta < -180) delta += 360;
    lastAngle = a;
    travelled += fabs(delta);
    accumulated += delta;                      /* clockwise (screen coords) = up */
    steps = fm_wheel_steps(&accumulated, WHEEL_DEG_PER_STEP);
    if (steps) [delegate clickWheel:self rotatedSteps:steps];
}

- (void)touchesEnded:(NSSet *)touches withEvent:(UIEvent *)e {
    CGPoint p = [[touches anyObject] locationInView:self];
    if (onCenter) {
        onCenter = NO; [self setNeedsDisplay];
        if ([self distanceOf:p] < [self innerRadius]) [delegate clickWheelCenter:self];
        return;
    }
    if (tracking && travelled < 8) {           /* a tap on the ring: which quadrant? */
        double a = [self angleOf:startPoint];
        if (a > -135 && a < -45) [delegate clickWheelMenu:self];
        else if (a >= -45 && a <= 45) [delegate clickWheelNext:self];
        else if (a > 45 && a < 135) [delegate clickWheelPlayPause:self];
        else [delegate clickWheelPrevious:self];
    }
    tracking = NO;
}
- (void)touchesCancelled:(NSSet *)t withEvent:(UIEvent *)e { tracking = NO; onCenter = NO; [self setNeedsDisplay]; }
@end
