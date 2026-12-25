// Sol: where the planets are right now, in the Mac menu bar.
// Everything is worked out on the Mac. Nothing is downloaded or sent.
#import <Cocoa/Cocoa.h>
#import <ServiceManagement/ServiceManagement.h>
#import "sky.h"

static NSString *const kName[SKY_POINTS] = { @"Sun", @"Moon", @"Mercury", @"Venus", @"Mars", @"Jupiter", @"Saturn", @"Uranus",
    @"Neptune", @"Pluto", @"Rahu", @"Ketu", @"Ascendant", @"Midheaven", @"Lilith" };
// U+FE0E asks for the plain symbol instead of the emoji.
static NSString *const kSymbol[SKY_POINTS] = { @"☉\uFE0E", @"☽\uFE0E", @"☿\uFE0E", @"♀\uFE0E", @"♂\uFE0E", @"♃\uFE0E", @"♄\uFE0E",
    @"♅\uFE0E", @"♆\uFE0E", @"♇\uFE0E", @"☊\uFE0E", @"☋\uFE0E", @"ASC", @"MC", @"⚸\uFE0E" };
static const int kOrder[SKY_POINTS] = { SUN, MOON, MERCURY, VENUS, MARS, JUPITER, SATURN, URANUS, NEPTUNE, PLUTO, RAHU, KETU, LILITH, ASC, MC };
static NSString *const kSign[12] = { @"Aries", @"Taurus", @"Gemini", @"Cancer", @"Leo", @"Virgo", @"Libra", @"Scorpio",
    @"Sagittarius", @"Capricorn", @"Aquarius", @"Pisces" };
static NSString *const kSignSymbol[12] = { @"♈\uFE0E", @"♉\uFE0E", @"♊\uFE0E", @"♋\uFE0E", @"♌\uFE0E", @"♍\uFE0E", @"♎\uFE0E", @"♏\uFE0E",
    @"♐\uFE0E", @"♑\uFE0E", @"♒\uFE0E", @"♓\uFE0E" };
static NSString *const kZodiac[SKY_ZODIACS] = { @"Sidereal (Lahiri)", @"Sidereal (Krishnamurti)", @"Sidereal (Fagan-Bradley)",
    @"Sidereal (Raman)", @"Tropical" };
static NSString *const kHouses[SKY_HOUSES] = { @"Placidus", @"Whole Sign", @"Equal" };
static NSString *const kNakshatra[27] = { @"Ashwini", @"Bharani", @"Krittika", @"Rohini", @"Mrigashira", @"Ardra", @"Punarvasu",
    @"Pushya", @"Ashlesha", @"Magha", @"P. Phalguni", @"U. Phalguni", @"Hasta", @"Chitra", @"Swati", @"Vishakha", @"Anuradha",
    @"Jyeshtha", @"Mula", @"P. Ashadha", @"U. Ashadha", @"Shravana", @"Dhanishtha", @"Shatabhisha", @"P. Bhadrapada",
    @"U. Bhadrapada", @"Revati" };
static NSString *const kShow[2] = { @"Sign", @"Nakshatra and Pada" };
static NSString *const kNodes[2] = { @"Mean", @"True" };
enum { SYMBOLS, TEXT, HIDDEN, MENU_SIGNS };
static NSString *const kMenuSigns[MENU_SIGNS] = { @"Symbols", @"Text", @"Hidden" };
static NSString *const kOrdinal[13] = { @"", @"1st", @"2nd", @"3rd", @"4th", @"5th", @"6th", @"7th", @"8th", @"9th", @"10th", @"11th", @"12th" };
static const NSUInteger kMostPins = 4;

static NSUserDefaults *settings(void) { return NSUserDefaults.standardUserDefaults; }
static int choice(NSString *key, int count) {              // a stored choice, or the first one
    NSInteger v = [settings() integerForKey:key];
    return v >= 0 && v < count ? (int)v : 0;
}

// Western astrology has its own names for the nodes, and uses Lilith. Fagan-Bradley is sidereal but Western.
static BOOL western(int zodiac) { return zodiac == TROPICAL || zodiac == FAGAN_BRADLEY; }
static NSString *nameOf(int point, int zodiac) {
    if (western(zodiac) && point == RAHU) return @"North Node";
    if (western(zodiac) && point == KETU) return @"South Node";
    return kName[point];
}

#pragma mark - Menu rows

// An ordinary menu item closes the menu when chosen. This looks like one but leaves the menu open.
// With columns it shows a planet: symbol, name, position, sign and house.
@interface Row : NSView
@property (nonatomic) BOOL on, label;          // a label only names the columns
@property (nonatomic) NSInteger number;
@property (nonatomic, copy) NSString *title, *mark;        // mark: a symbol drawn after the columns
@property (nonatomic, copy) NSArray<NSString *> *columns;
- (instancetype)initWithTitle:(NSString *)title width:(CGFloat)width target:(id)target action:(SEL)action;
@end

@implementation Row { __weak id _target; SEL _action; BOOL _hovered; NSImageView *_tick; }

- (instancetype)initWithTitle:(NSString *)title width:(CGFloat)width target:(id)target action:(SEL)action {
    CGFloat needed = ceil([title sizeWithAttributes:@{ NSFontAttributeName: [NSFont menuFontOfSize:0] }].width) + 60;
    if ((self = [super initWithFrame:NSMakeRect(0, 0, fmax(width, needed), 24)])) {
        _title = [title copy];
        _target = target;
        _action = action;
        self.autoresizingMask = NSViewWidthSizable;
        _tick = [[NSImageView alloc] initWithFrame:NSMakeRect(self.bounds.size.width - 32, 4, 16, 16)];
        _tick.image = [NSImage imageWithSystemSymbolName:@"checkmark" accessibilityDescription:nil];
        _tick.autoresizingMask = NSViewMinXMargin;
        _tick.hidden = YES;
        [self addSubview:_tick];
        [self addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect
            options:NSTrackingMouseEnteredAndExited | NSTrackingActiveAlways | NSTrackingInVisibleRect owner:self userInfo:nil]];
    }
    return self;
}

- (void)setTitle:(NSString *)title { _title = [title copy]; self.needsDisplay = YES; }
- (void)setColumns:(NSArray<NSString *> *)columns { _columns = [columns copy]; self.needsDisplay = YES; }
- (void)setMark:(NSString *)mark { _mark = [mark copy]; self.needsDisplay = YES; }
- (void)setOn:(BOOL)on { _on = on; _tick.hidden = !on; }
- (void)setHovered:(BOOL)hovered { _hovered = hovered; self.needsDisplay = YES; }
- (void)mouseEntered:(NSEvent *)e { [self setHovered:YES]; }
- (void)mouseExited:(NSEvent *)e { [self setHovered:NO]; }
- (void)viewDidMoveToWindow { [super viewDidMoveToWindow]; [self setHovered:NO]; }   // the menu opened or closed
- (BOOL)acceptsFirstMouse:(NSEvent *)e { return YES; }
- (void)choose { if (!_label) [NSApp sendAction:_action to:_target from:self]; }
- (void)mouseUp:(NSEvent *)e {
    if (NSPointInRect([self convertPoint:e.locationInWindow fromView:nil], self.bounds)) [self choose];
}

- (void)drawRect:(NSRect)dirty {
    if (_hovered && !_label) {
        [NSColor.controlAccentColor setFill];
        [[NSBezierPath bezierPathWithRoundedRect:NSInsetRect(self.bounds, 5, 0) xRadius:7 yRadius:7] fill];
    }
    NSColor *color = _label ? NSColor.secondaryLabelColor : _hovered ? NSColor.selectedMenuItemTextColor : NSColor.labelColor;
    _tick.contentTintColor = color;
    CGFloat size = [NSFont menuFontOfSize:0].pointSize - (_label ? 2 : 0);
    NSDictionary *style = @{ NSFontAttributeName: [NSFont monospacedDigitSystemFontOfSize:size weight:NSFontWeightRegular],
                             NSForegroundColorAttributeName: color };
    if (!_columns) { [self draw:_title at:16 style:style align:0]; return; }
    // Text starts at its place and the position ends at it. Symbols vary in width, so they're centred on it.
    static const CGFloat Left = 0, Centre = 0.5, Right = 1;                // how much of the width goes before x
    const struct { CGFloat x, align; } place[] = { { 23, Centre }, { 44, Left }, { 180, Right }, { 197, Centre },
        { 214, Left }, { 326, Left }, { 374, Centre } };
    NSMutableDictionary *larger = [style mutableCopy];     // the symbols are drawn small for their size
    larger[NSFontAttributeName] = [NSFont systemFontOfSize:size + 4];
    for (NSUInteger i = 0; i < _columns.count && i < 7; i++) {
        if (_label && i == 6) [self draw:_columns[i] at:place[i].x - 7 style:style align:Left];        // starts where the marks do
        else [self draw:_columns[i] at:place[i].x style:i == 0 || i == 3 ? larger : style align:place[i].align];
    }
    if (_mark) {                                           // in the same colour as the text, after any retrograde sign
        CGFloat centre = [_columns.lastObject length] ? 394 : 374;
        NSImage *image = [[NSImage imageWithSystemSymbolName:_mark accessibilityDescription:nil]
            imageWithSymbolConfiguration:[[NSImageSymbolConfiguration configurationWithPointSize:size - 1 weight:NSFontWeightRegular]
                configurationByApplyingConfiguration:[NSImageSymbolConfiguration configurationWithPaletteColors:@[ color ]]]];
        NSSize s = image.size;
        [image drawInRect:NSMakeRect(centre - s.width / 2, (self.bounds.size.height - s.height) / 2, s.width, s.height)];
    }
}

- (void)draw:(NSString *)text at:(CGFloat)x style:(NSDictionary *)style align:(CGFloat)align {
    NSSize s = [text sizeWithAttributes:style];
    [text drawAtPoint:NSMakePoint(x - s.width * align, (self.bounds.size.height - s.height) / 2) withAttributes:style];
}

// VoiceOver: a tick box it can read and press.
- (BOOL)isAccessibilityElement { return YES; }
- (NSAccessibilityRole)accessibilityRole { return _label ? NSAccessibilityStaticTextRole : NSAccessibilityCheckBoxRole; }
- (NSString *)accessibilityLabel { return _title; }
- (id)accessibilityValue { return _label ? (id)_title : @(_on); }
- (BOOL)accessibilityPerformPress { [self choose]; return !_label; }
@end

#pragma mark - Cities

@interface City : NSObject
@property (nonatomic, copy) NSString *name;
@property (nonatomic) double latitude, longitude;
@end
@implementation City
@end

// cities.txt lists the largest first, so the first match is usually the one meant.
static NSArray<City *> *loadCities(void) {
    NSString *path = [NSBundle.mainBundle pathForResource:@"cities" ofType:@"txt"];
    NSString *text = path ? [NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:nil] : nil;
    NSMutableArray<City *> *all = [NSMutableArray new];
    for (NSString *line in [text componentsSeparatedByString:@"\n"]) {
        NSArray<NSString *> *f = [line componentsSeparatedByString:@"|"];
        if (f.count != 3) continue;
        City *c = [City new];
        c.name = f[0]; c.latitude = f[1].doubleValue; c.longitude = f[2].doubleValue;
        [all addObject:c];
    }
    return all;
}

#pragma mark - App

@interface App : NSObject <NSApplicationDelegate, NSMenuDelegate, NSComboBoxDataSource>
@end

@implementation App {
    NSStatusItem *_item;
    NSMenu *_menu;
    NSMenuItem *_heading, *_moon, *_zodiacItem, *_housesItem, *_nodesItem, *_showItem, *_signsItem, *_cityItem;
    NSMutableArray<Row *> *_planets, *_zodiacs, *_systems, *_nodes, *_shows, *_signs;
    Row *_labels, *_login;
    NSTimer *_timer, *_live;                               // _live runs only while the menu is open
    NSArray<City *> *_cities;                              // only while choosing one
    Sky _sky;
}

- (void)applicationDidFinishLaunching:(NSNotification *)n {
    [settings() registerDefaults:@{ @"pins": @[ @(MOON) ], @"showSigns": @YES,
                                    @"city": @"Calgary, AB, Canada", @"latitude": @51.05, @"longitude": @-114.085 }];
    _item = [NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    _item.button.target = self;
    _item.button.action = @selector(iconClicked:);
    [_item.button sendActionOn:NSEventMaskLeftMouseUp | NSEventMaskRightMouseUp];
    [self buildMenu];
    [self refresh];

    // The Ascendant moves a degree in about four minutes, so twice a minute is plenty.
    __weak App *weak = self;
    _timer = [NSTimer timerWithTimeInterval:30 repeats:YES block:^(NSTimer *t) { [weak refresh]; }];
    _timer.tolerance = 5;
    [NSRunLoop.mainRunLoop addTimer:_timer forMode:NSRunLoopCommonModes];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserverForName:NSWorkspaceDidWakeNotification object:nil
        queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *note) { [weak refresh]; }];
    [NSNotificationCenter.defaultCenter addObserverForName:NSSystemClockDidChangeNotification object:nil
        queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *note) { [weak refresh]; }];
}

#pragma mark Menu

- (NSMenuItem *)add:(NSString *)title action:(SEL)action to:(NSMenu *)menu {
    NSMenuItem *i = [[NSMenuItem alloc] initWithTitle:title action:action keyEquivalent:@""];
    i.target = self;
    [menu addItem:i];
    return i;
}

- (Row *)addRow:(NSString *)title width:(CGFloat)width action:(SEL)action to:(NSMenu *)menu {
    Row *row = [[Row alloc] initWithTitle:title width:width target:self action:action];
    NSMenuItem *i = [NSMenuItem new];
    i.view = row;
    [menu addItem:i];
    return row;
}

- (NSMutableArray<Row *> *)addChoices:(NSString *const *)names count:(int)count action:(SEL)action to:(NSMenuItem *)item {
    NSMenu *m = [NSMenu new];
    NSMutableArray<Row *> *rows = [NSMutableArray new];
    for (int i = 0; i < count; i++) {
        Row *row = [self addRow:names[i] width:220 action:action to:m];
        row.number = i;
        [rows addObject:row];
    }
    item.submenu = m;
    return rows;
}

- (void)buildMenu {
    NSMenu *m = _menu = [NSMenu new];
    m.autoenablesItems = NO;
    m.delegate = self;
    _heading = [self add:@"" action:NULL to:m];
    _heading.enabled = NO;
    _labels = [self addRow:@"" width:440 action:NULL to:m];
    _labels.label = YES;
    _planets = [NSMutableArray new];
    for (int n = 0; n < SKY_POINTS; n++) {
        int i = kOrder[n];
        if (i == ASC) [m addItem:NSMenuItem.separatorItem];
        Row *row = [self addRow:kName[i] width:440 action:@selector(togglePin:) to:m];
        row.number = i;
        [_planets addObject:row];
    }
    [m addItem:NSMenuItem.separatorItem];
    _moon = [self add:@"" action:NULL to:m];
    _moon.enabled = NO;
    [m addItem:NSMenuItem.separatorItem];
    _zodiacItem = [self add:@"" action:NULL to:m];
    _zodiacs = [self addChoices:kZodiac count:SKY_ZODIACS action:@selector(chooseZodiac:) to:_zodiacItem];
    _housesItem = [self add:@"" action:NULL to:m];
    _systems = [self addChoices:kHouses count:SKY_HOUSES action:@selector(chooseHouses:) to:_housesItem];
    _showItem = [self add:@"" action:NULL to:m];
    _shows = [self addChoices:kShow count:2 action:@selector(chooseShow:) to:_showItem];
    _nodesItem = [self add:@"" action:NULL to:m];
    _nodes = [self addChoices:kNodes count:2 action:@selector(chooseNodes:) to:_nodesItem];
    _signsItem = [self add:@"" action:NULL to:m];
    _signs = [self addChoices:kMenuSigns count:MENU_SIGNS action:@selector(chooseSigns:) to:_signsItem];
    _cityItem = [self add:@"" action:@selector(chooseCity:) to:m];
    _login = [self addRow:@"Open at Login" width:440 action:@selector(toggleLogin:) to:m];
    [m addItem:NSMenuItem.separatorItem];
    NSMenuItem *quit = [self add:@"Quit Sol" action:@selector(terminate:) to:m];
    quit.target = NSApp;
}

- (void)iconClicked:(id)sender {
    if (_item.menu) return;                                // already opening it
    NSEvent *e = NSApp.currentEvent;
    // The click can arrive without its modifier keys, so check what's held down right now as well.
    NSEventModifierFlags held = e.modifierFlags | NSEvent.modifierFlags;
    if (e.type == NSEventTypeLeftMouseUp && (held & NSEventModifierFlagOption)) { [self astroBob]; return; }
    _item.menu = _menu;                                    // taken away again when it closes
    [_item.button performClick:nil];
}
- (void)menuWillOpen:(NSMenu *)menu {
    [self refresh];
    // Keep the open menu current. An open menu may not redraw by itself, so ask it to.
    [_live invalidate];
    __weak App *weak = self;
    _live = [NSTimer timerWithTimeInterval:2 repeats:YES block:^(NSTimer *t) { [weak refresh]; [weak redraw]; }];
    [NSRunLoop.mainRunLoop addTimer:_live forMode:NSRunLoopCommonModes];
    [NSRunLoop.mainRunLoop addTimer:_live forMode:NSEventTrackingRunLoopMode];
}
- (void)menuDidClose:(NSMenu *)menu {
    [_live invalidate];
    _live = nil;
    _item.menu = nil;
}
- (void)redraw {
    [_labels displayIfNeeded];
    for (Row *row in _planets) [row displayIfNeeded];
}

#pragma mark Showing the sky

// Changing a title makes an open menu lay itself out again, so only do it when there's something new.
static void setTitle(NSMenuItem *item, NSString *title) { if (![item.title isEqualToString:title]) item.title = title; }

- (void)refresh {
    double ut = NSDate.date.timeIntervalSince1970 / 86400 - 10957.5;       // days from noon UTC, 1 January 2000
    int zodiac = choice(@"zodiac", SKY_ZODIACS), houses = choice(@"houses", SKY_HOUSES),
        nodes = choice(@"nodes", 2), show = choice(@"show", 2);
    BOOL stars = show == 1 && !western(zodiac);            // nakshatras belong to the Vedic zodiacs
    _sky = sky_at(ut, [settings() doubleForKey:@"latitude"], [settings() doubleForKey:@"longitude"], zodiac, houses, nodes);

    NSArray<NSNumber *> *pins = [self pins];
    for (Row *row in _planets) {
        int i = (int)row.number, minutes = (int)floor(_sky.lon[i] * 60) % 21600;
        int sign = minutes / 1800, deg = minutes % 1800 / 60, min = minutes % 60;
        NSString *back = _sky.retrograde[i] ? @"℞" : @"";
        NSString *place = !stars ? kSign[sign] : [NSString stringWithFormat:@"%@ %d", kNakshatra[sky_nakshatra(_sky.lon[i])],
                                                  sky_pada(_sky.lon[i])];
        row.columns = @[ i == ASC || i == MC ? @"" : kSymbol[i], nameOf(i, zodiac), [NSString stringWithFormat:@"%d° %02d′", deg, min], kSignSymbol[sign],
                         place, kOrdinal[_sky.house[i]], back ];
        // What VoiceOver reads.
        row.title = [NSString stringWithFormat:@"%@, %d degrees %d minutes %@, %@house %d%@", nameOf(i, zodiac), deg, min, kSign[sign],
                     stars ? [NSString stringWithFormat:@"%@ pada %d, ", kNakshatra[sky_nakshatra(_sky.lon[i])], sky_pada(_sky.lon[i])] : @"",
                     _sky.house[i], _sky.retrograde[i] ? @", retrograde" : @""];
        int sun = sky_combust(&_sky, i, western(zodiac));
        row.mark = sun == COMBUST ? @"flame.fill" : sun == CAZIMI ? @"sun.max.fill" : nil;
        if (sun) row.title = [row.title stringByAppendingString:sun == COMBUST ? @", combust" : @", cazimi"];
        row.on = [pins containsObject:@(i)];
        if (i == LILITH && row.enclosingMenuItem.hidden == western(zodiac)) row.enclosingMenuItem.hidden = !western(zodiac);
    }
    _labels.columns = @[ @"", @"Planet", @"Position", @"", stars ? @"Nakshatra, Pada" : @"Sign", @"House", @"Status" ];
    _labels.title = stars ? @"Planet, position, nakshatra and pada, house, status" : @"Planet, position, sign, house, status";
    NSString *time = [NSDateFormatter localizedStringFromDate:NSDate.date dateStyle:NSDateFormatterMediumStyle
                                                    timeStyle:NSDateFormatterShortStyle];
    NSString *city = [settings() stringForKey:@"city"] ?: @"";
    setTitle(_heading, [NSString stringWithFormat:@"%@ · click a row to pin it", time]);
    setTitle(_moon, [NSString stringWithFormat:@"%@, %.0f%% lit", @(sky_moon_phase(_sky.moonAngle)),
                   (1 - cos(_sky.moonAngle * SKY_RAD)) * 50]);
    setTitle(_zodiacItem, [@"Zodiac: " stringByAppendingString:kZodiac[zodiac]]);
    setTitle(_housesItem, _sky.houses == houses ? [@"Houses: " stringByAppendingString:kHouses[houses]]
                                              : @"Houses: Whole Sign (no Placidus this far north or south)");
    setTitle(_cityItem, [NSString stringWithFormat:@"City: %@", city]);
    for (Row *row in _zodiacs) row.on = row.number == zodiac;
    for (Row *row in _systems) row.on = row.number == houses;
    setTitle(_showItem, [@"Show: " stringByAppendingString:kShow[show]]);
    if (_showItem.hidden != western(zodiac)) _showItem.hidden = western(zodiac);
    for (Row *row in _shows) row.on = row.number == show;
    setTitle(_nodesItem, [@"Lunar Nodes: " stringByAppendingString:kNodes[nodes]]);
    for (Row *row in _nodes) row.on = row.number == nodes;
    setTitle(_signsItem, [@"Signs in Menu Bar: " stringByAppendingString:kMenuSigns[self.menuSigns]]);
    for (Row *row in _signs) row.on = row.number == self.menuSigns;
    _login.on = self.opensAtLogin;
    [self showPins:pins];
}

// Symbols, text or hidden. Text to start with, unless an earlier version was set to hide them.
- (int)menuSigns {
    if (![settings() objectForKey:@"menuSigns"]) return [settings() boolForKey:@"showSigns"] ? TEXT : HIDDEN;
    return choice(@"menuSigns", MENU_SIGNS);
}

- (NSArray<NSNumber *> *)pins {
    NSMutableArray<NSNumber *> *good = [NSMutableArray new];
    for (id p in [settings() arrayForKey:@"pins"])
        if ([p isKindOfClass:NSNumber.class] && [p intValue] >= 0 && [p intValue] < SKY_POINTS && ![good containsObject:p] &&
            good.count < kMostPins) [good addObject:p];
    return good;
}

- (void)showPins:(NSArray<NSNumber *> *)pins {
    CGFloat size = 13;
    int signs = self.menuSigns;
    // A named colour, so macOS adjusts it to suit the menu bar.
    NSDictionary *plain = @{ NSFontAttributeName: [NSFont monospacedDigitSystemFontOfSize:size weight:NSFontWeightRegular],
                             NSForegroundColorAttributeName: NSColor.labelColor };
    NSMutableDictionary *larger = [plain mutableCopy];
    larger[NSFontAttributeName] = [NSFont systemFontOfSize:size + 3];
    larger[NSStrokeWidthAttributeName] = @(-2.5);          // the symbols come in one thin weight; this thickens them (negative: outline and fill)
    NSMutableAttributedString *title = [NSMutableAttributedString new];
    void (^put)(NSString *, NSDictionary *) = ^(NSString *text, NSDictionary *style) {
        [title appendAttributedString:[[NSAttributedString alloc] initWithString:text attributes:style]];
    };
    for (int n = 0; n < SKY_POINTS; n++) {                 // always in the same order
        int i = kOrder[n];
        if (![pins containsObject:@(i)] || (i == LILITH && !western(choice(@"zodiac", SKY_ZODIACS)))) continue;
        int minutes = (int)floor(_sky.lon[i] * 60) % 21600;
        if (title.length) put(@"   ", plain);
        put(kSymbol[i], i == ASC || i == MC ? plain : larger);
        put([NSString stringWithFormat:@" %d°", minutes % 1800 / 60], plain);
        if (signs == SYMBOLS) { put(@" ", plain); put(kSignSymbol[minutes / 1800], larger); }
        if (signs == TEXT) put([@" " stringByAppendingString:[kSign[minutes / 1800] substringToIndex:3]], plain);      // Ari, Tau, Gem
        if (_sky.retrograde[i]) put(@" ℞", plain);
    }
    NSStatusBarButton *button = _item.button;
    BOOL any = title.length > 0;
    button.image = any ? nil : [NSImage imageWithSystemSymbolName:@"sun.max.fill" accessibilityDescription:@"Sol"];
    button.imagePosition = any ? NSNoImage : NSImageOnly;
    if (![button.attributedTitle isEqualToAttributedString:title]) button.attributedTitle = title;
}

#pragma mark Choices

- (void)togglePin:(Row *)row {
    NSMutableArray<NSNumber *> *pins = [[self pins] mutableCopy];
    if ([pins containsObject:@(row.number)]) {
        [pins removeObject:@(row.number)];
    } else {
        if (pins.count >= kMostPins) [pins removeObjectAtIndex:0];        // make room: the oldest goes
        [pins addObject:@(row.number)];
    }
    [settings() setObject:pins forKey:@"pins"];
    [self refresh];
}

- (void)chooseZodiac:(Row *)row { [settings() setInteger:row.number forKey:@"zodiac"]; [self refresh]; }
- (void)chooseHouses:(Row *)row { [settings() setInteger:row.number forKey:@"houses"]; [self refresh]; }
- (void)chooseShow:(Row *)row { [settings() setInteger:row.number forKey:@"show"]; [self refresh]; }
- (void)chooseNodes:(Row *)row { [settings() setInteger:row.number forKey:@"nodes"]; [self refresh]; }
- (void)chooseSigns:(Row *)row { [settings() setInteger:row.number forKey:@"menuSigns"]; [self refresh]; }

- (NSInteger)numberOfItemsInComboBox:(NSComboBox *)box { return (NSInteger)_cities.count; }
- (id)comboBox:(NSComboBox *)box objectValueForItemAtIndex:(NSInteger)i {
    return i >= 0 && i < (NSInteger)_cities.count ? _cities[(NSUInteger)i].name : nil;
}
- (NSString *)comboBox:(NSComboBox *)box completedString:(NSString *)text { return [self cityMatching:text].name; }

- (City *)cityMatching:(NSString *)text {
    if (!text.length) return nil;
    NSStringCompareOptions loose = NSCaseInsensitiveSearch | NSDiacriticInsensitiveSearch;
    for (City *c in _cities)
        if ([c.name rangeOfString:text options:loose | NSAnchoredSearch].location != NSNotFound) return c;
    return nil;
}

// "51.05, -114.07"
- (City *)cityFromNumbers:(NSString *)text {
    NSScanner *scan = [NSScanner scannerWithString:text];
    double lat, lon;
    if (![scan scanDouble:&lat] || ![scan scanString:@"," intoString:NULL] || ![scan scanDouble:&lon] || !scan.atEnd ||
        fabs(lat) > 90 || fabs(lon) > 180) return nil;
    City *c = [City new];
    c.name = [NSString stringWithFormat:@"%.2f, %.2f", lat, lon];
    c.latitude = lat; c.longitude = lon;
    return c;
}

- (void)chooseCity:(id)sender {
    _cities = loadCities();
    NSComboBox *box = [[NSComboBox alloc] initWithFrame:NSMakeRect(0, 0, 300, 26)];
    box.usesDataSource = YES;
    box.dataSource = self;
    box.completes = YES;
    box.numberOfVisibleItems = 10;
    box.stringValue = [settings() stringForKey:@"city"] ?: @"";
    NSAlert *a = [NSAlert new];
    a.messageText = @"Where are you?";
    a.informativeText = @"The houses depend on it. Start typing a city, or enter a latitude and longitude such as 51.05, -114.07. "
                         "It stays on this Mac.";
    a.accessoryView = box;
    [a addButtonWithTitle:@"Set"];
    [a addButtonWithTitle:@"Cancel"];
    a.window.initialFirstResponder = box;
    [NSApp activateIgnoringOtherApps:YES];
    if ([a runModal] == NSAlertFirstButtonReturn) {
        NSString *text = [box.stringValue stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet];
        City *c = [self cityFromNumbers:text] ?: [self cityMatching:text];
        if (c) {
            [settings() setObject:c.name forKey:@"city"];
            [settings() setDouble:c.latitude forKey:@"latitude"];
            [settings() setDouble:c.longitude forKey:@"longitude"];
        } else if (text.length) {
            NSAlert *sorry = [NSAlert new];
            sorry.messageText = @"That city isn't in the list";
            sorry.informativeText = @"Try a larger one nearby, or enter its latitude and longitude. A few kilometres make little difference.";
            [sorry runModal];
        }
    }
    _cities = nil;
    [self refresh];
}

- (void)astroBob {
    [self refresh];
    NSAlert *a = [NSAlert new];
    a.messageText = @"AstroBob says:";
    a.informativeText = _sky.retrograde[MERCURY] ? @"Mercury is in retrograde. Save your work, then blame the planet anyway."
                                                 : @"Mercury is not in retrograde. You just forgot to save.";
    [NSApp activateIgnoringOtherApps:YES];
    [a runModal];
}

#pragma mark Open at Login

- (NSURL *)agentURL {
    return [NSURL fileURLWithPath:[NSHomeDirectory() stringByAppendingPathComponent:@"Library/LaunchAgents/ca.bobghosh.sol.login.plist"]];
}
- (BOOL)opensAtLogin {
    return SMAppService.mainAppService.status == SMAppServiceStatusEnabled ||
           [NSFileManager.defaultManager fileExistsAtPath:self.agentURL.path];
}
- (void)toggleLogin:(id)sender {
    SMAppService *s = SMAppService.mainAppService;
    NSFileManager *files = NSFileManager.defaultManager;
    NSURL *agent = self.agentURL;
    NSError *err = nil;
    BOOL ok = YES;
    if (self.opensAtLogin) {
        if (s.status == SMAppServiceStatusEnabled) ok = [s unregisterAndReturnError:&err];
        if (ok && [files fileExistsAtPath:agent.path]) ok = [files removeItemAtURL:agent error:&err];
    } else if (![s registerAndReturnError:&err]) {
        if (s.status == SMAppServiceStatusRequiresApproval) {
            // It was switched off in System Settings, and only the user can switch it back on.
            [_menu cancelTracking];
            [SMAppService openSystemSettingsLoginItems];
        } else {
            err = nil;
            NSDictionary *plist = @{
                @"Label": @"ca.bobghosh.sol.login",
                @"ProgramArguments": @[ @"/usr/bin/open", @"-g", @"-b", @"ca.bobghosh.sol" ],
                @"RunAtLoad": @YES,
                @"AssociatedBundleIdentifiers": @[ @"ca.bobghosh.sol" ],
            };
            ok = [files createDirectoryAtURL:agent.URLByDeletingLastPathComponent
                 withIntermediateDirectories:YES attributes:nil error:&err] && [plist writeToURL:agent error:&err];
        }
    }
    if (!ok && err) {
        [_menu cancelTracking];                            // close the menu before showing the message
        dispatch_async(dispatch_get_main_queue(), ^{ [[NSAlert alertWithError:err] runModal]; });
    }
    [self refresh];
}
@end

int main(void) {
    @autoreleasepool {
        static App *app;
        NSApplication *a = NSApplication.sharedApplication;
        [a setActivationPolicy:NSApplicationActivationPolicyAccessory];
        app = [App new];
        a.delegate = app;
        [a run];
    }
    return 0;
}
