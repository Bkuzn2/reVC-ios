//
//  main.m
//  vicecity
//

#import <UIKit/UIKit.h>
#import "AppDelegate.h"
#import <stdio.h>

int main(int argc, char * argv[]) {
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    NSString * appDelegateClassName;
    @autoreleasepool {
        appDelegateClassName = NSStringFromClass([AppDelegate class]);
    }
    return UIApplicationMain(argc, argv, nil, appDelegateClassName);
}

