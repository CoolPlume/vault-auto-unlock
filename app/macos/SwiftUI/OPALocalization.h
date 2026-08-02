#pragma once

#import <Foundation/Foundation.h>

#define OPA_LOCALIZED(key) NSLocalizedString((key), nil)

NS_INLINE NSString* OPACanonicalDisplayVersion(void) {
    NSBundle* bundle = NSBundle.mainBundle;
    id releaseValue =
        [bundle objectForInfoDictionaryKey:@"OPAReleaseDisplayVersion"];
    if ([releaseValue isKindOfClass:NSString.class] &&
        [releaseValue length] > 0) {
        return releaseValue;
    }
    id buildValue = [bundle objectForInfoDictionaryKey:@"CFBundleVersion"];
    id semanticValue =
        [bundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"];
    if (![buildValue isKindOfClass:NSString.class] ||
        ![semanticValue isKindOfClass:NSString.class] ||
        [buildValue length] == 0 || [semanticValue length] == 0) {
        return OPA_LOCALIZED(@"版本信息不可用");
    }
    return [NSString stringWithFormat:@"%@ (%@)", buildValue, semanticValue];
}
