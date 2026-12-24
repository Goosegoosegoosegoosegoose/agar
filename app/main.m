// The app only carries the plugin. iPadOS installs the plugin together with it.
#import <UIKit/UIKit.h>
#import "../plugin/AgarTheme.h"

// Papyrus by day, black pottery when the iPad is set to dark. The ornaments take the room above and below the words.
@interface HomeView : UIView
@property (nonatomic) UIView *words;
@end
@implementation HomeView
- (void)drawRect:(CGRect)rect {
    CGRect room = UIEdgeInsetsInsetRect(self.bounds, self.safeAreaInsets), words = self.words.frame;
    CGFloat left = room.origin.x + 16, wide = room.size.width - 32, top = room.origin.y + 10;
    AgarDrawFrieze(CGRectMake(left, top, wide, 22));
    AgarDrawMeander(CGRectMake(left, CGRectGetMaxY(room) - 30, wide, 22));
    AgarDrawVignette(CGRectMake(left, top + 34, wide, CGRectGetMinY(words) - top - 44));
}
- (void)layoutSubviews {
    [super layoutSubviews];
    [self setNeedsDisplay];
}
@end

@interface HomeViewController : UIViewController
@end
@implementation HomeViewController
- (void)loadView { self.view = [HomeView new]; }
- (void)viewDidLoad {
    [super viewDidLoad];
    HomeView *home = (HomeView *)self.view;
    home.backgroundColor = AgarPaper();
    UILabel *title = [UILabel new], *steps = [UILabel new];
    title.text = @"Petri is installed";
    title.font = AgarGreek(36);
    title.textColor = AgarColor(AgarTitle);
    steps.text = [NSString stringWithFormat:
        @"1.  Plug the grid into the iPad. It has to run agar.lua.\n\n"
        @"2.  Open AUM, add a MIDI track and pick Petri.\n\n"
        @"3.  In AUM's MIDI routing, connect \"Agar notes\" to a synth.\n\n"
        @"4.  Press play in AUM.\n\n"
        @"Without a synth: add an audio channel, and pick Petri with sounds as its instrument.\n\n"
        @"The grid lights up by itself. If it stays dark, open Petri in AUM and read its last line.\n\n"
        @"For a heading font of your own, hold the word Petri at the top of its window in AUM.\n\n"
        @"Version %@", NSBundle.mainBundle.infoDictionary[@"CFBundleShortVersionString"]];
    steps.font = AgarHand(22);
    steps.textColor = AgarColor(AgarInk);
    UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:@[ title, steps ]];
    stack.axis = UILayoutConstraintAxisVertical;
    stack.spacing = 16;
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    home.words = stack;
    [home addSubview:stack];
    for (UILabel *l in @[ title, steps ]) l.numberOfLines = 0;
    NSLayoutConstraint *low = [stack.bottomAnchor constraintEqualToAnchor:home.safeAreaLayoutGuide.bottomAnchor constant:-62], *wide = [stack.widthAnchor constraintEqualToConstant:600];
    low.priority = UILayoutPriorityDefaultHigh;
    wide.priority = UILayoutPriorityDefaultHigh;
    [NSLayoutConstraint activateConstraints:@[
        low, wide,
        [stack.topAnchor constraintGreaterThanOrEqualToAnchor:home.safeAreaLayoutGuide.topAnchor constant:44],
        [stack.centerXAnchor constraintEqualToAnchor:home.centerXAnchor],
        [stack.leadingAnchor constraintGreaterThanOrEqualToAnchor:home.safeAreaLayoutGuide.leadingAnchor constant:28],
    ]];
}
@end

@interface SceneDelegate : UIResponder <UIWindowSceneDelegate>
@property (nonatomic) UIWindow *window;
@end
@implementation SceneDelegate
- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options {
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
    self.window.rootViewController = [HomeViewController new];
    [self.window makeKeyAndVisible];
}
@end

@interface AppDelegate : UIResponder <UIApplicationDelegate>
@end
@implementation AppDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options { return YES; }
@end

int main(int argc, char *argv[]) {
    @autoreleasepool { return UIApplicationMain(argc, argv, nil, NSStringFromClass(AppDelegate.class)); }
}
