// The app only carries the plugin. iPadOS installs the plugin together with it.
#import <UIKit/UIKit.h>

@interface HomeViewController : UIViewController
@end
@implementation HomeViewController
- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor colorWithRed:.11 green:.13 blue:.13 alpha:1];
    UILabel *title = [UILabel new], *steps = [UILabel new];
    title.text = @"Petri is installed";
    title.font = [UIFont systemFontOfSize:32 weight:UIFontWeightHeavy];
    steps.text = [NSString stringWithFormat:
        @"1.  Plug the grid into the iPad, running agar.lua.\n\n"
        @"2.  Open AUM, add a MIDI track and pick Petri.\n\n"
        @"3.  In AUM's MIDI routing, connect \"Agar notes\" to a synth.\n\n"
        @"4.  Press play in AUM.\n\n"
        @"The grid should light up by itself. If it doesn't, open Petri in AUM and see what the last line says.\n\n"
        @"Version %@", NSBundle.mainBundle.infoDictionary[@"CFBundleShortVersionString"]];
    steps.font = [UIFont systemFontOfSize:19];
    UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:@[ title, steps ]];
    stack.axis = UILayoutConstraintAxisVertical;
    stack.spacing = 22;
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    [self.view addSubview:stack];
    for (UILabel *l in @[ title, steps ]) { l.numberOfLines = 0; l.textColor = UIColor.whiteColor; }
    [NSLayoutConstraint activateConstraints:@[
        [stack.centerYAnchor constraintEqualToAnchor:self.view.centerYAnchor],
        [stack.centerXAnchor constraintEqualToAnchor:self.view.centerXAnchor],
        [stack.widthAnchor constraintLessThanOrEqualToConstant:620],
        [stack.leadingAnchor constraintGreaterThanOrEqualToAnchor:self.view.leadingAnchor constant:28],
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
