#pragma once
#import <Foundation/Foundation.h>
#import <ApplicationServices/ApplicationServices.h>
#include <math.h>

typedef NS_ENUM(NSInteger, InputModifierMapping) {
    InputMappingDefault = 0,
    InputMappingSwapControlCommand,
    InputMappingSwapOptionCommand,
    InputMappingSwapControlOption,
    InputMappingControlToCommandOptionToControl,
    InputMappingControlToOptionOptionToCommand,
    InputMappingCount
};
typedef struct {
    InputModifierMapping mapping;
    bool smooth;
    double remainder[2];
} InputOptions;

// Accept NSUserDefaults or an in-memory dictionary for isolated tests.
static inline InputOptions inputOptionsFromDefaults(id defaults) {
    InputOptions options = {0};
    id mapping = [defaults objectForKey:@"ModifierMapping"];
    if ([mapping isKindOfClass:NSNumber.class] && [mapping integerValue] >= 0 &&
        [mapping integerValue] < InputMappingCount && [mapping doubleValue] == [mapping integerValue])
        options.mapping = (InputModifierMapping)[mapping integerValue];
    id smooth = [defaults objectForKey:@"SmoothScrolling"];
    options.smooth = [smooth isKindOfClass:NSNumber.class] && [smooth isEqualToNumber:@YES];
    return options;
}

// Translate physical evdev codes before tracking held keys. Each row is a
// permutation, so left/right releases and modifier flags use the same mapping.
static inline int inputMappedCode(InputModifierMapping mapping, int code) {
    static const int destinations[InputMappingCount][3] = {
        {29,56,125}, {125,56,29}, {29,125,56},
        {56,29,125}, {125,29,56}, {56,125,29}
    };
    if (mapping < 0 || mapping >= InputMappingCount) return code;
    int column;
    switch (code) {
        case 29: case 97: column=0; break;
        case 56: case 100: column=1; break;
        case 125: case 126: column=2; break;
        default: return code;
    }
    int left=destinations[mapping][column];
    if (code==97 || code==100 || code==126) return left==29 ? 97 : left==56 ? 100 : 126;
    return left;
}

static inline int inputScrollDelta(InputOptions *options, unsigned axis, double x) {
    if (axis>1 || !isfinite(x)) return 0;
    double pixels=fmax(-1000,fmin(1000,-x));
    if (!options->smooth) return (int)round(pixels);
    // Carry subpixel motion independently per axis; never synthesize inertia.
    pixels+=options->remainder[axis];
    int delta=(int)trunc(pixels);
    options->remainder[axis]=pixels-delta;
    return delta;
}
