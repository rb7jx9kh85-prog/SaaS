#import "FMControllers.h"
#import "FMTuner.h"
#include "../core/fm_band.h"

static NSString *FMFreqString(int khz) {
    char b[16];
    fm_format(khz, b, sizeof b);
    return [NSString stringWithFormat:@"%s MHz", b];
}

static void FMAlert(NSString *title, NSString *msg) {
    UIAlertView *a = [[UIAlertView alloc] initWithTitle:title message:msg delegate:nil cancelButtonTitle:@"OK" otherButtonTitles:nil];
    [a show];
    [a release];
}

static UINavigationController *FMNav(UIViewController *root) {
    UINavigationController *n = [[[UINavigationController alloc] initWithRootViewController:root] autorelease];
    n.navigationBar.barStyle = UIBarStyleBlackOpaque;
    return n;
}

/* ================================================================== favourites */
@implementation FMFavoritesController
+ (NSArray *)favorites {
    NSArray *a = [[NSUserDefaults standardUserDefaults] arrayForKey:@"favorites"];
    return a ? a : [NSArray array];
}
+ (BOOL)isFavorite:(int)khz { return [[self favorites] containsObject:[NSNumber numberWithInt:khz]]; }
+ (void)toggleFavorite:(int)khz {
    NSMutableArray *a = [NSMutableArray arrayWithArray:[self favorites]];
    NSNumber *n = [NSNumber numberWithInt:khz];
    if ([a containsObject:n]) [a removeObject:n]; else [a addObject:n];
    [a sortUsingSelector:@selector(compare:)];
    [[NSUserDefaults standardUserDefaults] setObject:a forKey:@"favorites"];
    [[NSUserDefaults standardUserDefaults] synchronize];
}
- (void)setDelegate:(id<FMFavoritesDelegate>)d { delegate = d; }

- (void)viewDidLoad {
    [super viewDidLoad];
    self.title = @"Favoris";
    self.tableView.backgroundColor = [UIColor blackColor];
    self.tableView.separatorColor = [UIColor colorWithWhite:0.25f alpha:1];
    self.navigationItem.rightBarButtonItem = [[[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemDone target:self action:@selector(done)] autorelease];
    self.navigationItem.leftBarButtonItem = [[[UIBarButtonItem alloc] initWithTitle:@"Recherche auto" style:UIBarButtonItemStyleBordered target:self action:@selector(scan)] autorelease];
}
- (void)done { [delegate favoritesControllerDidFinish:self]; }
- (void)scan {
    NSString *err = nil;
    if (![[FMTuner sharedTuner] scanBandError:&err])
        FMAlert(@"Recherche impossible", [NSString stringWithFormat:@"%@\n\nAucune station n'est inventée: la liste ne contient que vos favoris.", err]);
}
- (NSInteger)tableView:(UITableView *)t numberOfRowsInSection:(NSInteger)s {
    NSUInteger n = [[FMFavoritesController favorites] count];
    return n ? (NSInteger)n : 1;
}
- (UITableViewCell *)tableView:(UITableView *)t cellForRowAtIndexPath:(NSIndexPath *)ip {
    UITableViewCell *c = [t dequeueReusableCellWithIdentifier:@"f"];
    NSArray *fav = [FMFavoritesController favorites];
    if (!c) c = [[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:@"f"] autorelease];
    c.textLabel.textColor = [UIColor whiteColor];
    c.textLabel.font = [UIFont boldSystemFontOfSize:20];
    if ([fav count] == 0) {
        c.textLabel.text = @"Aucun favori (bouton ★ central)";
        c.textLabel.font = [UIFont systemFontOfSize:15];
        c.textLabel.textColor = [UIColor grayColor];
        c.selectionStyle = UITableViewCellSelectionStyleNone;
    } else {
        c.textLabel.text = FMFreqString([[fav objectAtIndex:(NSUInteger)ip.row] intValue]);
        c.selectionStyle = UITableViewCellSelectionStyleGray;
    }
    return c;
}
- (BOOL)tableView:(UITableView *)t canEditRowAtIndexPath:(NSIndexPath *)ip { return [[FMFavoritesController favorites] count] > 0; }
- (void)tableView:(UITableView *)t commitEditingStyle:(UITableViewCellEditingStyle)st forRowAtIndexPath:(NSIndexPath *)ip {
    NSArray *fav = [FMFavoritesController favorites];
    if (st != UITableViewCellEditingStyleDelete || (NSUInteger)ip.row >= [fav count]) return;
    [FMFavoritesController toggleFavorite:[[fav objectAtIndex:(NSUInteger)ip.row] intValue]];
    [t reloadData];
}
- (void)tableView:(UITableView *)t didSelectRowAtIndexPath:(NSIndexPath *)ip {
    NSArray *fav = [FMFavoritesController favorites];
    [t deselectRowAtIndexPath:ip animated:YES];
    if ((NSUInteger)ip.row < [fav count]) [delegate favoritesController:self didChooseFrequency:[[fav objectAtIndex:(NSUInteger)ip.row] intValue]];
}
@end

/* ================================================================== diagnostic */
@implementation FMDiagnosticController
- (void)dealloc { [textView release]; [spinner release]; [report release]; [pendingArgs release]; [super dealloc]; }

- (void)loadView {
    UIView *v = [[[UIView alloc] initWithFrame:CGRectMake(0, 0, 320, 416)] autorelease];
    UIToolbar *tb = [[[UIToolbar alloc] initWithFrame:CGRectMake(0, 372, 320, 44)] autorelease];
    UIBarButtonItem *probe = [[[UIBarButtonItem alloc] initWithTitle:@"Sondes…" style:UIBarButtonItemStyleBordered target:self action:@selector(askProbe)] autorelease];
    UIBarButtonItem *flex = [[[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemFlexibleSpace target:nil action:NULL] autorelease];
    UIBarButtonItem *mail = [[[UIBarButtonItem alloc] initWithTitle:@"E-mail" style:UIBarButtonItemStyleBordered target:self action:@selector(mail)] autorelease];
    v.backgroundColor = [UIColor blackColor];
    v.autoresizingMask = UIViewAutoresizingFlexibleHeight | UIViewAutoresizingFlexibleWidth;
    textView = [[UITextView alloc] initWithFrame:CGRectMake(0, 0, 320, 372)];
    textView.editable = NO;
    textView.font = [UIFont fontWithName:@"Courier" size:11];
    textView.backgroundColor = [UIColor blackColor];
    textView.textColor = [UIColor colorWithRed:0.75f green:0.92f blue:1 alpha:1];
    textView.autoresizingMask = UIViewAutoresizingFlexibleHeight | UIViewAutoresizingFlexibleWidth;
    tb.barStyle = UIBarStyleBlackOpaque;
    tb.autoresizingMask = UIViewAutoresizingFlexibleTopMargin | UIViewAutoresizingFlexibleWidth;
    [tb setItems:[NSArray arrayWithObjects:probe, flex, mail, nil]];
    spinner = [[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleWhiteLarge];
    spinner.center = CGPointMake(160, 180);
    spinner.hidesWhenStopped = YES;
    [v addSubview:textView];
    [v addSubview:tb];
    [v addSubview:spinner];
    self.view = v;
    self.title = @"Diagnostic";
    self.navigationItem.leftBarButtonItem = [[[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemDone target:self action:@selector(close)] autorelease];
    self.navigationItem.rightBarButtonItem = [[[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemRefresh target:self action:@selector(runPassive)] autorelease];
}

- (void)viewDidLoad { [super viewDidLoad]; [self runPassive]; }
- (void)close { [self dismissModalViewControllerAnimated:YES]; }

- (NSString *)summaryOf:(NSString *)r {
    NSDictionary *v = [FMDiagnostics verdictsFromReport:r];
    NSMutableString *s = [NSMutableString stringWithString:@"=== RÉSUMÉ ===\n"];
    static NSString *const keys[] = {
        @"verdict.device", @"Appareil",
        @"verdict.chip", @"Présence de la puce",
        @"verdict.controller", @"Accès au contrôleur",
        @"verdict.fm_functions", @"Fonctions FM",
        @"verdict.fm_node", @"Arbre matériel FM",
        @"verdict.signal", @"Réception d'un signal",
        @"audio.route", @"Route audio actuelle",
        @"audio.fm_route", @"Routage audio FM",
        @"verdict.audio", @"Sortie audio FM",
        @"probe.result", @"Dernière sonde"
    };
    int i;
    for (i = 0; i < (int)(sizeof keys / sizeof keys[0]); i += 2) {
        NSString *val = [v objectForKey:keys[i]];
        if (val) [s appendFormat:@"• %@ : %@\n", keys[i + 1], val];
    }
    [s appendString:@"\n=== DÉTAILS ===\n"];
    return s;
}

- (void)setBusy:(BOOL)b {
    busy = b;
    if (b) [spinner startAnimating]; else [spinner stopAnimating];
    self.navigationItem.rightBarButtonItem.enabled = !b;
}

- (void)showReport:(NSString *)r {
    NSString *path;
    [report release];
    r = [r stringByAppendingString:[FMDiagnostics bluetoothSectionOnMainThread]];
    report = [[NSString stringWithFormat:@"%@%@", [self summaryOf:r], r] retain];
    path = [FMDiagnostics saveReport:report];
    textView.text = [NSString stringWithFormat:@"%@\n(Rapport enregistré: %@)\n", report, path ? path : @"échec d'écriture"];
    [self setBusy:NO];
    [[FMTuner sharedTuner] applyDiagnosticReport:r];
}

- (void)passiveThread {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSString *r = [FMDiagnostics runPassive];
    [self performSelectorOnMainThread:@selector(showReport:) withObject:r waitUntilDone:YES];
    [pool release];
}

- (void)probeThread:(NSArray *)args {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSString *r = [FMDiagnostics runProbe:args];
    [self performSelectorOnMainThread:@selector(showReport:) withObject:r waitUntilDone:YES];
    [pool release];
}

- (void)runPassive {
    if (busy) return;
    [self setBusy:YES];
    textView.text = @"Diagnostic passif en cours (aucune commande matérielle envoyée)…";
    [self performSelectorInBackground:@selector(passiveThread) withObject:nil];
}

- (int)dialKHz {
    int k = [[FMTuner sharedTuner] frequencyKHz];
    return (k >= 87500 && k <= 108000) ? k : 100000;
}

- (void)askProbe {
    UIActionSheet *sheet;
    char b[16];
    if (busy) return;
    fm_format([self dialKHz], b, sizeof b);
    sheet = [[UIActionSheet alloc] initWithTitle:@"Sondes matérielles (avancé). Bluetooth doit être activé ; il est coupé ~5 s."
                                        delegate:self cancelButtonTitle:@"Annuler" destructiveButtonTitle:nil
                               otherButtonTitles:@"1. Sonde HCI (lecture seule)", @"2. Sonde FM (lecture seule)",
                                                 [NSString stringWithFormat:@"3. Test de syntonisation %s MHz", b], nil];
    sheet.actionSheetStyle = UIActionSheetStyleBlackOpaque;
    [sheet showInView:self.view];
    [sheet release];
}

- (void)confirm:(NSString *)title message:(NSString *)msg args:(NSArray *)args {
    UIAlertView *a = [[UIAlertView alloc] initWithTitle:title message:msg delegate:self
                                      cancelButtonTitle:@"Annuler" otherButtonTitles:@"Lancer", nil];
    [pendingArgs release];
    pendingArgs = [args retain];
    [a show];
    [a release];
}

- (void)actionSheet:(UIActionSheet *)sheet clickedButtonAtIndex:(NSInteger)i {
    char b[16];
    int khz = [self dialKHz];
    if (i == sheet.cancelButtonIndex) return;
    fm_format(khz, b, sizeof b);
    switch (i - sheet.firstOtherButtonIndex) {
    case 0:
        [self confirm:@"Sonde HCI" message:@"Arrête temporairement BTServer, puis envoie UNIQUEMENT des commandes Bluetooth "
                                            "standard en lecture seule (Read_Local_Version, Read_Local_Features). BTServer est "
                                            "relancé ensuite, sans modification persistante."
                 args:[NSArray arrayWithObjects:@"hci-probe", @"--confirm", nil]];
        break;
    case 1:
        [self confirm:@"Sonde FM (expérimental)" message:@"Comme la sonde HCI, puis LIT 5 registres FM avec la commande "
                                                         "constructeur 0xFC15 (issue de rétro-ingénierie Android, non vérifiée "
                                                         "sur le firmware Apple). Aucune écriture."
                 args:[NSArray arrayWithObjects:@"fm-probe", @"--confirm", nil]];
        break;
    case 2:
        [self confirm:@"Test de syntonisation (expérimental)"
              message:[NSString stringWithFormat:@"Si la sonde FM réussit : allume le cœur FM, écrit %s MHz, relit la "
                                                  "fréquence, puis ÉTEINT la FM. Écritures volatiles uniquement (effacées au "
                                                  "redémarrage du Bluetooth). Aucun son n'est attendu : la sortie audio FM de "
                                                  "l'iPhone 3GS est inconnue.", b]
                 args:[NSArray arrayWithObjects:@"fm-tune", @"--confirm", [NSString stringWithFormat:@"%d", khz], nil]];
        break;
    }
}

- (void)alertView:(UIAlertView *)a clickedButtonAtIndex:(NSInteger)i {
    if (i != a.cancelButtonIndex && pendingArgs) {
        [self setBusy:YES];
        textView.text = [NSString stringWithFormat:@"%@ en cours…", a.title];
        [self performSelectorInBackground:@selector(probeThread:) withObject:pendingArgs];
    }
    [pendingArgs release];
    pendingArgs = nil;
}

- (void)mail {
    MFMailComposeViewController *m;
    if (![MFMailComposeViewController canSendMail]) {
        FMAlert(@"E-mail indisponible", @"Aucun compte de messagerie. Le rapport est aussi enregistré dans "
                "/var/mobile/Media/FMRadio3GS/diagnostic.txt (accessible par USB).");
        return;
    }
    m = [[MFMailComposeViewController alloc] init];
    m.mailComposeDelegate = self;
    [m setSubject:@"FM Radio 3GS — rapport de diagnostic"];
    [m setMessageBody:(report ? report : @"") isHTML:NO];
    [self presentModalViewController:m animated:YES];
    [m release];
}

- (void)mailComposeController:(MFMailComposeViewController *)c didFinishWithResult:(MFMailComposeResult)r error:(NSError *)e {
    [self dismissModalViewControllerAnimated:YES];
}
@end

/* ================================================================== radio */
@implementation FMRadioViewController
- (void)dealloc {
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    [display release]; [scale release]; [wheel release]; [super dealloc];
}

- (void)loadView {
    FMBackgroundView *bg = [[[FMBackgroundView alloc] initWithFrame:CGRectMake(0, 0, 320, 460)] autorelease];
    FMHeaderView *head = [[[FMHeaderView alloc] initWithFrame:CGRectMake(0, 0, 320, 44)] autorelease];
    FMSilverButton *diag = [FMSilverButton buttonWithTitle:@"Diag." frame:CGRectMake(6, 7, 62, 30)];
    FMSilverButton *fav = [FMSilverButton buttonWithTitle:@"Favoris" frame:CGRectMake(244, 7, 70, 30)];
    [head setTitle:@"Radio"];
    [diag addTarget:self action:@selector(showDiagnostic) forControlEvents:UIControlEventTouchUpInside];
    [fav addTarget:self action:@selector(showFavorites) forControlEvents:UIControlEventTouchUpInside];
    [head addSubview:diag];
    [head addSubview:fav];
    display = [[FMDisplayView alloc] initWithFrame:CGRectMake(8, 52, 304, 166)];
    scale = [[FMTuningScaleView alloc] initWithFrame:CGRectMake(8, 226, 304, 44)];
    wheel = [[FMClickWheel alloc] initWithFrame:CGRectMake(70, 278, 180, 180)];
    [scale setDelegate:self];
    [wheel setDelegate:self];
    [bg addSubview:head];
    [bg addSubview:display];
    [bg addSubview:scale];
    [bg addSubview:wheel];
    self.view = bg;
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(refresh) name:@"FMTunerChanged" object:nil];
    [self refresh];
}

- (void)refresh {
    FMTuner *t = [FMTuner sharedTuner];
    int k = [t frequencyKHz];
    [display setFrequencyKHz:k];
    [display setFavorite:[FMFavoritesController isFavorite:k]];
    [display setTunerAvailable:[t isAvailable]];
    [display setSignalLevel:[t signalLevel]];
    [display setRDSName:[t rdsName] text:[t rdsText]];
    [display setStatusText:[t isAvailable] ? @"" : @"TUNER FM INDISPONIBLE — touchez Diag."];
    [scale setFrequencyKHz:k];
    [scale setFavorites:[FMFavoritesController favorites]];
}

- (void)tuneTo:(int)k { [[FMTuner sharedTuner] setFrequencyKHz:k]; [self refresh]; }

- (void)diagnosticFinished:(NSString *)r { [[FMTuner sharedTuner] applyDiagnosticReport:r]; }

- (void)showDiagnostic {
    FMDiagnosticController *d = [[[FMDiagnosticController alloc] init] autorelease];
    [self presentModalViewController:FMNav(d) animated:YES];
}
- (void)showFavorites {
    FMFavoritesController *f = [[[FMFavoritesController alloc] initWithStyle:UITableViewStylePlain] autorelease];
    [f setDelegate:self];
    [self presentModalViewController:FMNav(f) animated:YES];
}
- (void)viewWillAppear:(BOOL)a { [super viewWillAppear:a]; [self refresh]; }

/* FMFavoritesDelegate */
- (void)favoritesController:(FMFavoritesController *)c didChooseFrequency:(int)khz { [self tuneTo:khz]; [self dismissModalViewControllerAnimated:YES]; }
- (void)favoritesControllerDidFinish:(FMFavoritesController *)c { [self dismissModalViewControllerAnimated:YES]; [self refresh]; }

/* FMTuningScaleDelegate */
- (void)tuningScale:(FMTuningScaleView *)s didSelectFrequency:(int)khz { [self tuneTo:khz]; }

/* FMClickWheelDelegate */
- (void)clickWheel:(FMClickWheel *)w rotatedSteps:(int)steps { [self tuneTo:fm_step([[FMTuner sharedTuner] frequencyKHz], steps, 1)]; }
- (void)clickWheelMenu:(FMClickWheel *)w { [self showFavorites]; }
- (void)seek:(BOOL)up {
    NSString *err = nil;
    if (![[FMTuner sharedTuner] seekUp:up error:&err]) FMAlert(@"Recherche impossible", err);
    [self refresh];
}
- (void)clickWheelPrevious:(FMClickWheel *)w { [self seek:NO]; }
- (void)clickWheelNext:(FMClickWheel *)w { [self seek:YES]; }
- (void)clickWheelPlayPause:(FMClickWheel *)w {
    NSString *err = nil;
    if (![[FMTuner sharedTuner] togglePowerError:&err]) FMAlert(@"Lecture impossible", err);
}
- (void)clickWheelCenter:(FMClickWheel *)w {
    [FMFavoritesController toggleFavorite:[[FMTuner sharedTuner] frequencyKHz]];
    [self refresh];
}
@end

/* ================================================================== app delegate */
@implementation FMAppDelegate
- (void)startupDiagnostic {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSString *r = [FMDiagnostics runPassive];
    [radio performSelectorOnMainThread:@selector(diagnosticFinished:) withObject:r waitUntilDone:NO];
    [pool release];
}

- (void)applicationDidFinishLaunching:(UIApplication *)app {
    FMTrace("applicationDidFinishLaunching");
    [app setStatusBarStyle:UIStatusBarStyleBlackOpaque animated:NO];
    window = [[UIWindow alloc] initWithFrame:[[UIScreen mainScreen] bounds]];
    window.backgroundColor = [UIColor blackColor];
    radio = [[FMRadioViewController alloc] init];
    radio.view.frame = [[UIScreen mainScreen] applicationFrame];
    [window addSubview:radio.view];
    FMTrace("interface créée");
    [window makeKeyAndVisible];
    FMTrace("fenêtre affichée");
    [self performSelectorInBackground:@selector(startupDiagnostic) withObject:nil];
}

- (void)applicationWillTerminate:(UIApplication *)app { [[NSUserDefaults standardUserDefaults] synchronize]; }
- (void)dealloc { [radio release]; [window release]; [super dealloc]; }
@end
