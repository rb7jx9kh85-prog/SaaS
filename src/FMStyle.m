#import "FMStyle.h"

void FMAddRoundedRect(CGContextRef ctx, CGRect r, CGFloat rad) {
    CGFloat minx = CGRectGetMinX(r), maxx = CGRectGetMaxX(r), miny = CGRectGetMinY(r), maxy = CGRectGetMaxY(r);
    CGContextMoveToPoint(ctx, minx + rad, miny);
    CGContextAddArcToPoint(ctx, maxx, miny, maxx, maxy, rad);
    CGContextAddArcToPoint(ctx, maxx, maxy, minx, maxy, rad);
    CGContextAddArcToPoint(ctx, minx, maxy, minx, miny, rad);
    CGContextAddArcToPoint(ctx, minx, miny, maxx, miny, rad);
    CGContextClosePath(ctx);
}

void FMFillVerticalGradientRGB(CGContextRef ctx, CGRect r, const CGFloat a[4], const CGFloat b[4]) {
    CGFloat comps[8];
    CGFloat locs[2] = { 0.0f, 1.0f };
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGGradientRef g;
    int i;
    for (i = 0; i < 4; i++) { comps[i] = a[i]; comps[4 + i] = b[i]; }
    g = CGGradientCreateWithColorComponents(cs, comps, locs, 2);
    CGContextDrawLinearGradient(ctx, g, CGPointMake(r.origin.x, CGRectGetMinY(r)), CGPointMake(r.origin.x, CGRectGetMaxY(r)), 0);
    CGGradientRelease(g);
    CGColorSpaceRelease(cs);
}

void FMFillVerticalGradient(CGContextRef ctx, CGRect r, CGFloat top, CGFloat bottom, CGFloat alpha) {
    CGFloat a[4], b[4];
    a[0] = a[1] = a[2] = top;    a[3] = alpha;
    b[0] = b[1] = b[2] = bottom; b[3] = alpha;
    FMFillVerticalGradientRGB(ctx, r, a, b);
}

/* -drawInRect:withFont:lineBreakMode:alignment: exists since iPhone OS 2.0; only the *names* of its
 * parameter types (NSLineBreakMode/NSTextAlignment, formerly UILineBreakMode/UITextAlignment) are
 * annotated iOS 6 in the SDK headers. The values (tail truncation = 4, alignment 0/1/2) never changed,
 * so the availability error is silenced for this single call only. */
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability"
void FMDrawText(NSString *s, CGRect r, UIFont *f, int alignment) {
    [s drawInRect:r withFont:f lineBreakMode:(NSLineBreakMode)4 alignment:(NSTextAlignment)alignment];
}
#pragma clang diagnostic pop

/* ---- seven segment digits ---- */
/*  segments: a top, b upper-right, c lower-right, d bottom, e lower-left, f upper-left, g middle */
static const unsigned char kSeg[10] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F };

static void segPoly(CGContextRef ctx, CGPoint p0, CGPoint p1, CGFloat t) {
    /* hexagonal segment between p0 and p1 (horizontal or vertical), thickness t */
    CGFloat h = t / 2.0f;
    if (fabs(p0.y - p1.y) < 0.5f) {
        CGContextMoveToPoint(ctx, p0.x, p0.y);
        CGContextAddLineToPoint(ctx, p0.x + h, p0.y - h);
        CGContextAddLineToPoint(ctx, p1.x - h, p1.y - h);
        CGContextAddLineToPoint(ctx, p1.x, p1.y);
        CGContextAddLineToPoint(ctx, p1.x - h, p1.y + h);
        CGContextAddLineToPoint(ctx, p0.x + h, p0.y + h);
    } else {
        CGContextMoveToPoint(ctx, p0.x, p0.y);
        CGContextAddLineToPoint(ctx, p0.x + h, p0.y + h);
        CGContextAddLineToPoint(ctx, p1.x + h, p1.y - h);
        CGContextAddLineToPoint(ctx, p1.x, p1.y);
        CGContextAddLineToPoint(ctx, p1.x - h, p1.y - h);
        CGContextAddLineToPoint(ctx, p0.x - h, p0.y + h);
    }
    CGContextClosePath(ctx);
}

static void drawDigit(CGContextRef ctx, CGRect r, int digit, UIColor *lit, UIColor *ghost) {
    CGFloat t = r.size.width * 0.18f, g = t * 0.18f;
    CGFloat x0 = r.origin.x + t / 2, x1 = CGRectGetMaxX(r) - t / 2;
    CGFloat y0 = r.origin.y + t / 2, y2 = CGRectGetMaxY(r) - t / 2, y1 = (y0 + y2) / 2;
    CGFloat sk = r.size.width * 0.08f; /* slight italic skew like an LCD */
    CGPoint P[6];
    int s, mask = (digit >= 0 && digit <= 9) ? kSeg[digit] : 0;
    P[0] = CGPointMake(x0 + sk, y0); P[1] = CGPointMake(x1 + sk, y0);
    P[2] = CGPointMake(x0 + sk / 2, y1); P[3] = CGPointMake(x1 + sk / 2, y1);
    P[4] = CGPointMake(x0, y2); P[5] = CGPointMake(x1, y2);
    for (s = 0; s < 7; s++) {
        CGPoint a, b;
        switch (s) {
        case 0: a = P[0]; b = P[1]; a.x += g; b.x -= g; break;
        case 1: a = P[1]; b = P[3]; a.y += g; b.y -= g; break;
        case 2: a = P[3]; b = P[5]; a.y += g; b.y -= g; break;
        case 3: a = P[4]; b = P[5]; a.x += g; b.x -= g; break;
        case 4: a = P[2]; b = P[4]; a.y += g; b.y -= g; break;
        case 5: a = P[0]; b = P[2]; a.y += g; b.y -= g; break;
        default: a = P[2]; b = P[3]; a.x += g; b.x -= g; break;
        }
        if (s == 1 || s == 2 || s == 4 || s == 5) {
            /* vertical-ish segment: draw as a skewed quad */
            CGFloat h = t / 2.0f;
            CGContextMoveToPoint(ctx, a.x, a.y);
            CGContextAddLineToPoint(ctx, a.x + h, a.y + h);
            CGContextAddLineToPoint(ctx, b.x + h, b.y - h);
            CGContextAddLineToPoint(ctx, b.x, b.y);
            CGContextAddLineToPoint(ctx, b.x - h, b.y - h);
            CGContextAddLineToPoint(ctx, a.x - h, a.y + h);
            CGContextClosePath(ctx);
        } else {
            segPoly(ctx, a, b, t);
        }
        CGContextSetFillColorWithColor(ctx, ((mask >> s) & 1) ? lit.CGColor : ghost.CGColor);
        CGContextFillPath(ctx);
    }
}

void FMDrawSevenSegmentString(CGContextRef ctx, NSString *s, CGRect r, UIColor *lit, UIColor *ghost) {
    /* right-aligned; always reserves 3 integer digits + point + 1 decimal: "888.8" */
    CGFloat h = r.size.height, w = h * 0.52f, gap = h * 0.12f, dot = h * 0.12f;
    CGFloat x = CGRectGetMaxX(r);
    NSInteger i, n = (NSInteger)[s length];
    int slot = 0;
    for (i = n - 1; i >= 0 || slot < 5; i--, slot++) {
        unichar c = (i >= 0) ? [s characterAtIndex:(NSUInteger)i] : ' ';
        if (slot == 1) { /* decimal point slot */
            CGRect d = CGRectMake(x - dot - gap * 0.3f, CGRectGetMaxY(r) - dot, dot, dot);
            CGContextSetFillColorWithColor(ctx, c == '.' ? lit.CGColor : ghost.CGColor);
            CGContextFillRect(ctx, d);
            x -= dot + gap * 0.6f;
            if (c != '.') i++; /* point missing: retry this character as a digit */
            continue;
        }
        if (slot > 4) break;
        x -= w;
        drawDigit(ctx, CGRectMake(x, r.origin.y, w, h), (c >= '0' && c <= '9') ? (int)(c - '0') : -1, lit, ghost);
        x -= gap;
    }
}
