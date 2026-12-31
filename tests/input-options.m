#import "../native/input-options.h"
#include <assert.h>

int main(void) {
    @autoreleasepool {
        InputOptions base=inputOptionsFromDefaults(@{});
        assert(base.mapping==InputMappingDefault && !base.smooth);
        for (id invalid in @[@(-1), @(InputMappingCount), @1.5, @"1", NSNull.null]) {
            InputOptions bad=inputOptionsFromDefaults(@{@"ModifierMapping":invalid,@"SmoothScrolling":invalid});
            assert(bad.mapping==InputMappingDefault && !bad.smooth);
        }
        const int codes[]={29,56,125,97,100,126};
        const int expected[][6]={
            {29,56,125,97,100,126}, {125,56,29,126,100,97},
            {29,125,56,97,126,100}, {56,29,125,100,97,126},
            {125,29,56,126,97,100}, {56,125,29,100,126,97}
        };
        for (NSInteger i=0;i<InputMappingCount;i++) {
            InputOptions o=inputOptionsFromDefaults(@{@"ModifierMapping":@(i)});
            assert(o.mapping==i);
            for (int k=0;k<128;k++) {
                int want=k;
                for (int j=0;j<6;j++) if (k==codes[j]) want=expected[i][j];
                assert(inputMappedCode(o.mapping,k)==want);
            }
        }
        assert(inputScrollDelta(&base,0,0.5)==-1 && inputScrollDelta(&base,1,-0.5)==1);
        assert(inputScrollDelta(&base,1,0.4)==0 && inputScrollDelta(&base,1,0.4)==0);
        assert(inputScrollDelta(&base,0,2000)==-1000);
        InputOptions smooth=inputOptionsFromDefaults(@{@"SmoothScrolling":@YES});
        assert(smooth.smooth && inputScrollDelta(&smooth,0,0.75)==0);
        assert(inputScrollDelta(&smooth,1,-0.5)==0);
        assert(inputScrollDelta(&smooth,0,NAN)==0 && inputScrollDelta(&smooth,2,1)==0);
        assert(inputScrollDelta(&smooth,0,0.25)==-1 && inputScrollDelta(&smooth,1,-0.5)==1);
        assert(inputScrollDelta(&smooth,0,-0.75)==0 && inputScrollDelta(&smooth,0,0.75)==0);
        assert(inputScrollDelta(&smooth,1,-1e10)==1000);
        puts("input options: defaults, six layouts, independent fractional scroll and bounds passed");
    }
}
