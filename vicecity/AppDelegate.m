//
//  AppDelegate.m
//  vicecity
//

#import "AppDelegate.h"
#import <SDL2/SDL.h>

@interface AppDelegate ()

@end

@implementation AppDelegate


- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)launchOptions {
    SDL_SetMainReady();
    return YES;
}


#pragma mark - UISceneSession lifecycle

@end
