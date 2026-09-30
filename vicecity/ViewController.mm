//
//  ViewController.mm
//  vicecity
//

#import "ViewController.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <OpenGLES/ES2/gl.h>
#import <SDL2/SDL.h>
#import <unistd.h>
#import "vicecity.h"

static NSString * const kGamePathDefaultsKey = @"game_path";

@interface ViewController () <UIDocumentPickerDelegate, UITextFieldDelegate>

@property (nonatomic, strong) UILabel *titleLabel;
@property (nonatomic, strong) UIButton *menuButton;
@property (nonatomic, strong) UITextField *pathField;
@property (nonatomic, strong) UIButton *browseButton;
@property (nonatomic, strong) UIButton *launchButton;
@property (nonatomic, copy) NSString *currentGamePath;

@end

@implementation ViewController

- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor systemBackgroundColor];
    [self buildToolbar];
    [self buildForm];
    [self loadSavedPath];
    
}

- (void)buildToolbar {
    UIView *toolbar = [[UIView alloc] init];
    toolbar.translatesAutoresizingMaskIntoConstraints = NO;
    toolbar.backgroundColor = [UIColor systemBlueColor];
    [self.view addSubview:toolbar];

    self.titleLabel = [[UILabel alloc] init];
    self.titleLabel.translatesAutoresizingMaskIntoConstraints = NO;
    self.titleLabel.text = @"reVC";
    self.titleLabel.textColor = [UIColor whiteColor];
    self.titleLabel.font = [UIFont boldSystemFontOfSize:22.0];
    [toolbar addSubview:self.titleLabel];

    self.menuButton = [UIButton buttonWithType:UIButtonTypeSystem];
    self.menuButton.translatesAutoresizingMaskIntoConstraints = NO;
    [self.menuButton setTitle:@"\u22EF" forState:UIControlStateNormal];
    self.menuButton.tintColor = [UIColor whiteColor];
    self.menuButton.titleLabel.font = [UIFont boldSystemFontOfSize:26.0];
    [self.menuButton addTarget:self action:@selector(showMenu) forControlEvents:UIControlEventTouchUpInside];
    [toolbar addSubview:self.menuButton];

    UILayoutGuide *safeArea = self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [toolbar.topAnchor constraintEqualToAnchor:self.view.topAnchor],
        [toolbar.leadingAnchor constraintEqualToAnchor:self.view.leadingAnchor],
        [toolbar.trailingAnchor constraintEqualToAnchor:self.view.trailingAnchor],
        [toolbar.bottomAnchor constraintEqualToAnchor:safeArea.topAnchor constant:56],
        [self.titleLabel.leadingAnchor constraintEqualToAnchor:toolbar.leadingAnchor constant:16],
        [self.titleLabel.centerYAnchor constraintEqualToAnchor:toolbar.bottomAnchor constant:-20],
        [self.menuButton.trailingAnchor constraintEqualToAnchor:toolbar.trailingAnchor constant:-16],
        [self.menuButton.centerYAnchor constraintEqualToAnchor:self.titleLabel.centerYAnchor],
    ]];
}

- (void)buildForm {
    self.pathField = [[UITextField alloc] init];
    self.pathField.translatesAutoresizingMaskIntoConstraints = NO;
    self.pathField.borderStyle = UITextBorderStyleRoundedRect;
    self.pathField.placeholder = @"Path to game files";
    self.pathField.delegate = self;
    self.pathField.autocapitalizationType = UITextAutocapitalizationTypeNone;
    self.pathField.autocorrectionType = UITextAutocorrectionTypeNo;
    [self.pathField addTarget:self action:@selector(pathFieldChanged) forControlEvents:UIControlEventEditingChanged];
    [self.view addSubview:self.pathField];

    self.browseButton = [UIButton buttonWithType:UIButtonTypeSystem];
    self.browseButton.translatesAutoresizingMaskIntoConstraints = NO;
    [self.browseButton setTitle:@"Browse" forState:UIControlStateNormal];
    self.browseButton.titleLabel.font = [UIFont systemFontOfSize:17.0];
    [self.browseButton addTarget:self action:@selector(browseTapped) forControlEvents:UIControlEventTouchUpInside];
    [self.view addSubview:self.browseButton];

    self.launchButton = [UIButton buttonWithType:UIButtonTypeSystem];
    self.launchButton.translatesAutoresizingMaskIntoConstraints = NO;
    [self.launchButton setTitle:@"Launch" forState:UIControlStateNormal];
    self.launchButton.titleLabel.font = [UIFont boldSystemFontOfSize:17.0];
    self.launchButton.backgroundColor = [UIColor systemBlueColor];
    [self.launchButton setTitleColor:[UIColor whiteColor] forState:UIControlStateNormal];
    self.launchButton.layer.cornerRadius = 8.0;
    self.launchButton.contentEdgeInsets = UIEdgeInsetsMake(10, 24, 10, 24);
    [self.launchButton addTarget:self action:@selector(launchTapped) forControlEvents:UIControlEventTouchUpInside];
    [self.view addSubview:self.launchButton];

    UILayoutGuide *safeArea = self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [self.pathField.topAnchor constraintEqualToAnchor:safeArea.topAnchor constant:24],
        [self.pathField.leadingAnchor constraintEqualToAnchor:safeArea.leadingAnchor constant:16],
        [self.pathField.trailingAnchor constraintEqualToAnchor:safeArea.trailingAnchor constant:-16],
        [self.pathField.heightAnchor constraintEqualToConstant:44],
        [self.browseButton.topAnchor constraintEqualToAnchor:self.pathField.bottomAnchor constant:16],
        [self.browseButton.leadingAnchor constraintEqualToAnchor:safeArea.leadingAnchor constant:16],
        [self.launchButton.centerYAnchor constraintEqualToAnchor:self.browseButton.centerYAnchor],
        [self.launchButton.trailingAnchor constraintEqualToAnchor:safeArea.trailingAnchor constant:-16],
    ]];
}

- (void)testSDLTapped {
    // Simple SDL + OpenGL ES test window
    NSLog(@"Test SDL button tapped - creating test window");
    
    SDL_SetMainReady();
    
    // Initialize SDL with video subsystem
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        NSLog(@"SDL_Init failed: %s", SDL_GetError());
        return;
    }
    
    // Set OpenGL ES attributes for iOS
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    
    // Create SDL window with OpenGL ES support
    SDL_Window* window = SDL_CreateWindow(
        "SDL Test",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        640, 480,
        SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE
    );
    
    if (!window) {
        NSLog(@"SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return;
    }
    
    SDL_GLContext context = SDL_GL_CreateContext(window);
    if (!context) {
        NSLog(@"SDL_GL_CreateContext failed: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return;
    }
    
    SDL_GL_MakeCurrent(window, context);
    SDL_GL_SetSwapInterval(1);
    
    NSLog(@"SDL Window created successfully, starting render loop");
    
    // Simple render loop - show for 5 seconds
    int frames = 0;
    while (frames < 300) { // 5 seconds at 60fps
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                frames = 300;
                break;
            }
        }
        
        // Clear with a color to verify rendering works
        float hue = (frames % 60) / 60.0f;
        glClearColor(hue, 0.5f, 1.0f - hue, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        
        SDL_GL_SwapWindow(window);
        frames++;
        SDL_Delay(16); // ~60fps
    }
    
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    
    NSLog(@"SDL Test completed");
}

- (NSString *)defaultGamePath {
    NSArray *paths = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
    return [paths.firstObject stringByAppendingPathComponent:@"revc"];
}

- (void)loadSavedPath {
    NSString *saved = [[NSUserDefaults standardUserDefaults] stringForKey:kGamePathDefaultsKey];
    self.currentGamePath = (saved.length > 0) ? saved : [self defaultGamePath];
    self.pathField.text = self.currentGamePath;
}

- (void)pathFieldChanged {
    self.currentGamePath = self.pathField.text;
    [[NSUserDefaults standardUserDefaults] setObject:self.currentGamePath forKey:kGamePathDefaultsKey];
}

- (void)showMenu {
    UIAlertController *sheet = [UIAlertController alertControllerWithTitle:nil
                                                                     message:nil
                                                              preferredStyle:UIAlertControllerStyleActionSheet];
    __weak typeof(self) weakSelf = self;
    [sheet addAction:[UIAlertAction actionWithTitle:@"About"
                                               style:UIAlertActionStyleDefault
                                             handler:^(UIAlertAction * _Nonnull action) {
        [weakSelf showAbout];
    }]];
    [sheet addAction:[UIAlertAction actionWithTitle:@"Cancel" style:UIAlertActionStyleCancel handler:nil]];
    sheet.popoverPresentationController.sourceView = self.menuButton;
    sheet.popoverPresentationController.sourceRect = self.menuButton.bounds;
    [self presentViewController:sheet animated:YES completion:nil];
}

- (void)showAbout {
    UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"About"
                                                                     message:@"iOS launcher for reVC."
                                                              preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault handler:nil]];
    [self presentViewController:alert animated:YES completion:nil];
}

- (void)browseTapped {
    UIDocumentPickerViewController *picker;
    if (@available(iOS 14.0, *)) {
        picker = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:@[UTTypeFolder]];
    } else {
        picker = [[UIDocumentPickerViewController alloc] initWithDocumentTypes:@[@"public.folder"]
                                                                          inMode:UIDocumentPickerModeOpen];
    }
    picker.delegate = self;
    [self presentViewController:picker animated:YES completion:nil];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller
didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    NSURL *folderURL = urls.firstObject;
    if (!folderURL) return;
    [folderURL startAccessingSecurityScopedResource];
    self.currentGamePath = folderURL.path;
    self.pathField.text = self.currentGamePath;
    [[NSUserDefaults standardUserDefaults] setObject:self.currentGamePath forKey:kGamePathDefaultsKey];
}

- (void)launchTapped {
    [self.pathField resignFirstResponder];
    NSString *gamePath = self.pathField.text;
    NSString *checkFile = [gamePath stringByAppendingPathComponent:@"models/gta3.img"];
    if (![[NSFileManager defaultManager] fileExistsAtPath:checkFile]) {
        UIAlertController *alert = [UIAlertController alertControllerWithTitle:@"Game files not found"
            message:@"An error occurred while trying to start the application.\n\nError: gta3.img not found. Check your file path"
            preferredStyle:UIAlertControllerStyleAlert];
        [alert addAction:[UIAlertAction actionWithTitle:@"Exit" style:UIAlertActionStyleDefault handler:nil]];
        [self presentViewController:alert animated:YES completion:nil];
        return;
    }
    self.currentGamePath = gamePath;
    [[NSUserDefaults standardUserDefaults] setObject:gamePath forKey:kGamePathDefaultsKey];

    // COMPLETELY hide and remove launcher window from view hierarchy
    UIWindow *appWindow = self.view.window;
    if (appWindow) {
        appWindow.hidden = YES;
        appWindow.alpha = 0.0;
        appWindow.windowLevel = UIWindowLevelNormal - 1000;  // Way below everything
        printf("ViewController: Launcher window hidden, alpha=0, level=%f\n", appWindow.windowLevel);
    }
    
    // Also hide the view controller
    self.view.hidden = YES;
    self.view.alpha = 0.0;

    // Change to game directory BEFORE SDL init
    chdir([gamePath fileSystemRepresentation]);
    printf("Changed to game directory: %s\n", [gamePath UTF8String]);

    // Let SDL initialize itself through the engine
    // The engine's startSDL2 will create the window properly
    SDL_SetMainReady();
    
    printf("Starting game engine...\n");
    char *engineArgv[] = { (char *)"vicecity", NULL };
    vicecity_engine_main(1, engineArgv);

    // Restore launcher window when game exits
    printf("ViewController: Game engine exited, restoring launcher\n");
    if (appWindow) {
        appWindow.hidden = NO;
        appWindow.alpha = 1.0;
        appWindow.windowLevel = UIWindowLevelNormal;
        [appWindow makeKeyAndVisible];
    }
    self.view.hidden = NO;
    self.view.alpha = 1.0;
}

- (UIWindow *)findSDLWindow {
    for (UIWindow *window in [UIApplication sharedApplication].windows) {
        NSString *className = NSStringFromClass([window class]);
        if ([className rangeOfString:@"SDL_uikitwindow"].location != NSNotFound ||
            [className rangeOfString:@"SDL_uikit"].location != NSNotFound) {
            return window;
        }
    }
    return nil;
}

- (void)configureSDLWindow {
    UIWindow *window = [self findSDLWindow];
    if (!window) {
        printf("configureSDLWindow: SDL window not found\n");
        return;
    }

    window.hidden = NO;
    window.backgroundColor = [UIColor blackColor];
    window.opaque = YES;

    if (window.rootViewController && window.rootViewController.view) {
        window.rootViewController.view.backgroundColor = [UIColor blackColor];
        window.rootViewController.view.opaque = YES;
    }

    printf("configureSDLWindow: configured SDL window for display\n");
}

- (void)makeSDLWindowKey {
    UIWindow *window = [self findSDLWindow];
    if (!window) {
        printf("makeSDLWindowKey: SDL window not found\n");
        return;
    }

    [window makeKeyAndVisible];
    window.windowLevel = UIWindowLevelNormal + 1;
    printf("makeSDLWindowKey: SDL window is now key and frontmost\n");
}

- (BOOL)textFieldShouldReturn:(UITextField *)textField {
    [textField resignFirstResponder];
    return YES;
}

@end
