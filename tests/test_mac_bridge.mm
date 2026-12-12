#import <Foundation/Foundation.h>
#import <InputMethodKit/InputMethodKit.h>
#import "PersonalIME-Swift.h"
#import "../src/mac_client/ImeBridge.h"
#import "../src/mac_client/PersonalIMEInputController.h"
#include <algorithm>
#include <iostream>
#include <cstdlib>

@implementation CandidatePanelController {
    BOOL _isVisible;
    NSArray<NSString *> *_lastCandidates;
    NSInteger _lastSelectedIndex;
    NSString *_lastNotice;
}
+ (CandidatePanelController *)shared {
    static CandidatePanelController *inst = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{ inst = [[CandidatePanelController alloc] init]; });
    return inst;
}
- (BOOL)isVisible { return _isVisible; }
- (NSArray<NSString *> *)lastCandidates { return _lastCandidates ?: @[]; }
- (NSInteger)lastSelectedIndex { return _lastSelectedIndex; }
- (NSString *)lastNotice { return _lastNotice; }
- (void)showCandidates:(NSArray<NSString *> *)candidates
          reverseCodes:(NSArray<NSString *> *)reverseCodes
              isPinned:(NSArray<NSNumber *> *)isPinned
         selectedIndex:(NSInteger)selectedIndex
                  page:(NSInteger)page
            totalPages:(NSInteger)totalPages
               atPoint:(CGPoint)point {
    if (candidates.count == 0) {
        [self hidePanel];
        return;
    }
    _isVisible = YES;
    _lastCandidates = [candidates copy];
    _lastNotice = nil;
    // Match production CandidateWindow.swift clamping behavior identically
    NSInteger maxIdx = (NSInteger)candidates.count - 1;
    _lastSelectedIndex = std::min(std::max(selectedIndex, (NSInteger)0), maxIdx);
}
- (void)showNotice:(NSString *)text atPoint:(CGPoint)point {
    if (text.length == 0) {
        [self hidePanel];
        return;
    }
    _isVisible = YES;
    _lastCandidates = @[];
    _lastNotice = [text copy];
    _lastSelectedIndex = 0;
}
- (void)updateSelection:(NSInteger)index page:(NSInteger)page totalPages:(NSInteger)totalPages {
    if (_lastCandidates.count == 0) {
        return;
    }
    NSInteger maxIdx = (NSInteger)_lastCandidates.count - 1;
    _lastSelectedIndex = std::min(std::max(index, (NSInteger)0), maxIdx);
}
- (void)hidePanel {
    _isVisible = NO;
    _lastCandidates = @[];
    _lastNotice = nil;
    _lastSelectedIndex = 0;
}
@end

@implementation SettingsWindowController
+ (SettingsWindowController *)shared {
    static SettingsWindowController *inst = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{ inst = [[SettingsWindowController alloc] init]; });
    return inst;
}
- (void)show {}
@end

@interface MockMacTextInputClient : NSObject
@property (nonatomic, copy) NSString *markedText;
@property (nonatomic, strong) NSMutableString *committedBuffer;
- (void)reset;
@end

@implementation MockMacTextInputClient
- (instancetype)init {
    self = [super init];
    if (self) {
        _markedText = @"";
        _committedBuffer = [NSMutableString string];
    }
    return self;
}
- (void)reset {
    _markedText = @"";
    [_committedBuffer setString:@""];
}
- (void)setMarkedText:(id)string selectionRange:(NSRange)selectionRange replacementRange:(NSRange)replacementRange {
    if ([string isKindOfClass:[NSAttributedString class]]) {
        _markedText = [(NSAttributedString *)string string];
    } else if ([string isKindOfClass:[NSString class]]) {
        _markedText = (NSString *)string;
    } else {
        _markedText = @"";
    }
}
- (void)insertText:(id)string replacementRange:(NSRange)replacementRange {
    NSString *plain = [string isKindOfClass:[NSAttributedString class]]
        ? [(NSAttributedString *)string string]
        : (NSString *)string;
    if (plain.length > 0) {
        [_committedBuffer appendString:plain];
    }
}
- (NSRange)selectedRange {
    return NSMakeRange(_committedBuffer.length, 0);
}
- (NSDictionary *)attributesForCharacterIndex:(NSUInteger)index lineHeightRectangle:(NSRect *)lineRect {
    if (lineRect) *lineRect = NSZeroRect;
    return @{};
}
@end

#define TEST_ASSERT(expr) \
    do { \
        if (!(expr)) { \
            std::cerr << "Assertion failed: " #expr << " at " << __FILE__ << ":" << __LINE__ << std::endl; \
            std::exit(1); \
        } \
    } while (0)

int main(int argc, const char * argv[]) {
    @autoreleasepool {
        std::cout << "=== Running macOS ImeBridge Feature & Policy Verification ===" << std::endl;

        NSString *tempDir = NSTemporaryDirectory();
        NSString *testDbPath = [tempDir stringByAppendingPathComponent:[NSString stringWithFormat:@"test_mac_%u_%lld.db", arc4random(), (long long)[[NSDate date] timeIntervalSince1970]]];

        NSString *cwd = [[NSFileManager defaultManager] currentDirectoryPath];
        NSString *dictDir = [cwd stringByAppendingPathComponent:@"data/dictionaries"];
        if (![[NSFileManager defaultManager] fileExistsAtPath:[dictDir stringByAppendingPathComponent:@"pinyin.dict"]]) {
            dictDir = [[cwd stringByDeletingLastPathComponent] stringByAppendingPathComponent:@"data/dictionaries"];
        }

        setenv("PERSONALIME_DB_PATH", testDbPath.UTF8String, 1);
        setenv("PERSONALIME_DICT_DIR", dictDir.UTF8String, 1);

        ImeEngineBridge *bridge = [ImeEngineBridge sharedBridge];
        BOOL initialized = [bridge initializeIfNeeded];
        TEST_ASSERT(initialized);
        TEST_ASSERT(bridge.isReady);
        std::cout << "[PASS] ImeEngineBridge initialized successfully" << std::endl;

        // 1. Policy defaults
        TEST_ASSERT([[bridge primaryScheme] isEqualToString:@"wubi"]);
        TEST_ASSERT([bridge mixedInputEnabled] == YES);
        std::cout << "[PASS] Default policy verified (wubi + mixed input)" << std::endl;

        // 2. Wubi Query
        NSArray<ImeCandidate *> *wubiCands = [bridge queryCoordinatorWithCode:@"aaaa"];
        TEST_ASSERT(wubiCands.count > 0);
        TEST_ASSERT([wubiCands[0].text isEqualToString:@"工"]);
        std::cout << "[PASS] Wubi query verified ('aaaa' -> '工')" << std::endl;

        // 3. Reverse lookup and mixed input (typing pinyin under Wubi primary mode)
        NSArray<ImeCandidate *> *pinyinUnderWubi = [bridge queryCoordinatorWithCode:@"zhongwen"];
        TEST_ASSERT(pinyinUnderWubi.count > 0);
        std::cout << "[PASS] Waterfall recall verified ('zhongwen' returned " << pinyinUnderWubi.count << " candidates)" << std::endl;

        // 4. Smart macros: "date", "sj" (time) placed right after normal top candidate
        NSArray<ImeCandidate *> *macroCands = [bridge queryCoordinatorWithCode:@"date"];
        TEST_ASSERT(macroCands.count > 1);
        TEST_ASSERT([macroCands[1].text containsString:@"年"]);
        std::cout << "[PASS] Smart dynamic macro verified ('date' -> #1 '" << [macroCands[0].text UTF8String]
                  << "', #2 '" << [macroCands[1].text UTF8String] << "')" << std::endl;

        NSArray<ImeCandidate *> *sjCands = [bridge queryCoordinatorWithCode:@"sj"];
        TEST_ASSERT(sjCands.count > 1);
        TEST_ASSERT([sjCands[0].text isEqualToString:@"查"]);
        TEST_ASSERT([sjCands[1].text containsString:@":"]);
        std::cout << "[PASS] Smart dynamic macro verified ('sj' -> #1 '" << [sjCands[0].text UTF8String]
                  << "', #2 '" << [sjCands[1].text UTF8String] << "')" << std::endl;

        // 5. Commit 2nd-place macro candidate & verify it does not learn/promote ahead of normal primary candidate
        TEST_ASSERT([bridge commitCandidateAtIndex:1]);
        NSArray<ImeCandidate *> *sjAfterMacroCommit = [bridge queryCoordinatorWithCode:@"sj"];
        TEST_ASSERT(sjAfterMacroCommit.count > 1);
        TEST_ASSERT([sjAfterMacroCommit[0].text isEqualToString:@"查"]);
        TEST_ASSERT([sjAfterMacroCommit[1].text containsString:@":"]);
        std::cout << "[PASS] 2nd-place macro commit verified (no frequency promotion over primary '查')" << std::endl;

        // 5b. Pinned user candidate coexistence: pinned stays #1, macro stays #2
        NSString *pinnedSjId = [bridge addUserEntryWithText:@"置顶测试词" scheme:@"wubi" code:@"sj"];
        TEST_ASSERT(pinnedSjId.length > 0);
        TEST_ASSERT([bridge pinCandidateWithScheme:@"wubi" code:@"sj" entryId:pinnedSjId rank:1]);
        NSArray<ImeCandidate *> *sjWithPin = [bridge queryCoordinatorWithCode:@"sj"];
        TEST_ASSERT(sjWithPin.count > 2);
        TEST_ASSERT([sjWithPin[0].text isEqualToString:@"置顶测试词"] && sjWithPin[0].isPinned);
        TEST_ASSERT([sjWithPin[1].text containsString:@":"]);
        TEST_ASSERT([bridge unpinCandidateWithScheme:@"wubi" code:@"sj" entryId:pinnedSjId]);
        TEST_ASSERT([bridge deleteUserEntryWithId:pinnedSjId]);
        std::cout << "[PASS] Pinned candidate + 2nd-place macro coexistence verified" << std::endl;

        // 5c. Mixed input disabled: macro ordering under pure Wubi and pure Pinyin
        [bridge setMixedInputEnabled:NO];
        TEST_ASSERT([bridge mixedInputEnabled] == NO);
        NSArray<ImeCandidate *> *pureWubiSj = [bridge queryCoordinatorWithCode:@"sj"];
        TEST_ASSERT(pureWubiSj.count > 1);
        TEST_ASSERT([pureWubiSj[0].text isEqualToString:@"查"]);
        TEST_ASSERT([pureWubiSj[1].text containsString:@":"]);
        NSArray<ImeCandidate *> *pureWubiDate = [bridge queryCoordinatorWithCode:@"date"];
        TEST_ASSERT(pureWubiDate.count > 0);
        TEST_ASSERT([pureWubiDate[0].text containsString:@"年"]);
        [bridge setMixedInputEnabled:YES];
        std::cout << "[PASS] Mixed-input disabled macro ordering verified" << std::endl;

        // 5d. Real PersonalIMEInputController keystroke tests for v+number macros & normal digit selection
        MockMacTextInputClient *mockClient = [[MockMacTextInputClient alloc] init];
        PersonalIMEInputController *controller = [[PersonalIMEInputController alloc] initWithServer:nil
                                                                                           delegate:nil
                                                                                             client:mockClient];
        // Keystroke sequence: v -> 1 -> 2 -> 3 -> 4 -> 5 -> Space
        for (NSString *key in @[@"v", @"1", @"2", @"3", @"4", @"5"]) {
            TEST_ASSERT([controller inputText:key client:mockClient] == YES);
            TEST_ASSERT(mockClient.committedBuffer.length == 0);
        }
        TEST_ASSERT([mockClient.markedText isEqualToString:@"v12345"]);
        TEST_ASSERT([controller inputText:@" " client:mockClient] == YES);
        TEST_ASSERT([mockClient.markedText isEqualToString:@""]);
        TEST_ASSERT([mockClient.committedBuffer isEqualToString:@"壹万贰仟叁佰肆拾伍元整"]);
        std::cout << "[PASS] macOS keystroke input 'v12345' + Space committed '壹万贰仟叁佰肆拾伍元整'" << std::endl;

        // Keystroke sequence with '0', decimal '.', arrow down to 2nd candidate, and Space: v100.56
        [mockClient reset];
        for (NSString *key in @[@"v", @"1", @"0", @"0", @".", @"5", @"6"]) {
            TEST_ASSERT([controller inputText:key client:mockClient] == YES);
            TEST_ASSERT(mockClient.committedBuffer.length == 0);
        }
        TEST_ASSERT([mockClient.markedText isEqualToString:@"v100.56"]);
        TEST_ASSERT([controller didCommandBySelector:@selector(moveDown:) client:mockClient] == YES);
        TEST_ASSERT([controller inputText:@" " client:mockClient] == YES);
        TEST_ASSERT([mockClient.committedBuffer isEqualToString:@"壹佰点伍陆"]);
        std::cout << "[PASS] macOS keystroke input 'v100.56' + Down + Space committed '壹佰点伍陆'" << std::endl;

        // Normal digit selection outside v+number mode: 's' -> 'j' -> '2' commits 2nd candidate (time macro)
        [mockClient reset];
        TEST_ASSERT([controller inputText:@"s" client:mockClient] == YES);
        TEST_ASSERT([controller inputText:@"j" client:mockClient] == YES);
        TEST_ASSERT([mockClient.markedText isEqualToString:@"sj"]);
        TEST_ASSERT([controller inputText:@"2" client:mockClient] == YES);
        TEST_ASSERT([mockClient.markedText isEqualToString:@""]);
        TEST_ASSERT([mockClient.committedBuffer containsString:@":"]);
        std::cout << "[PASS] macOS keystroke input 'sj' + '2' committed time macro '"
                  << [mockClient.committedBuffer UTF8String] << "'" << std::endl;

        // 5e. P1 regression: 33-char fractional input 'v0.123456789012345678901234567899' must NOT silently truncate or commit wrong value
        [mockClient reset];
        NSString *longFrac = @"v0.123456789012345678901234567899";
        for (NSUInteger i = 0; i < longFrac.length; ++i) {
            NSString *chStr = [longFrac substringWithRange:NSMakeRange(i, 1)];
            TEST_ASSERT([controller inputText:chStr client:mockClient] == YES);
            TEST_ASSERT(mockClient.committedBuffer.length == 0);
        }
        TEST_ASSERT([mockClient.markedText isEqualToString:longFrac]);
        TEST_ASSERT([CandidatePanelController shared].isVisible == YES);
        TEST_ASSERT([CandidatePanelController shared].lastCandidates.count == 0);
        TEST_ASSERT([[CandidatePanelController shared].lastNotice containsString:@"超出数值范围"]);
        // Space, digits, and candidate panel click must all refuse to commit any truncated/wrong value
        TEST_ASSERT([controller inputText:@" " client:mockClient] == YES);
        TEST_ASSERT([controller inputText:@"1" client:mockClient] == YES);
        [[CandidatePanelController shared].delegate candidatePanelDidSelectWithIndexOnPage:0];
        TEST_ASSERT(mockClient.committedBuffer.length == 0);
        TEST_ASSERT([controller didCommandBySelector:@selector(cancelOperation:) client:mockClient] == YES);
        TEST_ASSERT([mockClient.markedText isEqualToString:@""]);
        std::cout << "[PASS] 33-char v-number overflow displayed non-selectable notice and blocked Space/click commit" << std::endl;

        // 5f. P2 regression: >12 integer digits 'v1234567890123' shows non-selectable notice, blocks Space, and recovers on Backspace
        [mockClient reset];
        NSString *overInt = @"v1234567890123";
        for (NSUInteger i = 0; i < overInt.length; ++i) {
            NSString *chStr = [overInt substringWithRange:NSMakeRange(i, 1)];
            TEST_ASSERT([controller inputText:chStr client:mockClient] == YES);
        }
        TEST_ASSERT([mockClient.markedText isEqualToString:@"v1234567890123"]);
        TEST_ASSERT([CandidatePanelController shared].isVisible == YES);
        TEST_ASSERT([CandidatePanelController shared].lastCandidates.count == 0);
        TEST_ASSERT([[CandidatePanelController shared].lastNotice containsString:@"超出数值范围"]);
        TEST_ASSERT([controller inputText:@" " client:mockClient] == YES);
        TEST_ASSERT(mockClient.committedBuffer.length == 0);
        // Backspace once -> 12 integer digits 'v123456789012' recovers valid candidates (clears notice) and commits cleanly
        TEST_ASSERT([controller didCommandBySelector:@selector(deleteBackward:) client:mockClient] == YES);
        TEST_ASSERT([mockClient.markedText isEqualToString:@"v123456789012"]);
        TEST_ASSERT([CandidatePanelController shared].isVisible == YES);
        TEST_ASSERT([CandidatePanelController shared].lastNotice == nil);
        TEST_ASSERT([CandidatePanelController shared].lastCandidates.count == 3);
        TEST_ASSERT([CandidatePanelController shared].lastSelectedIndex == 0);
        TEST_ASSERT([controller inputText:@" " client:mockClient] == YES);
        TEST_ASSERT([mockClient.committedBuffer isEqualToString:@"壹仟贰佰叁拾肆亿伍仟陆佰柒拾捌万玖仟零壹拾贰元整"]);
        std::cout << "[PASS] 13-digit integer overflow non-selectable notice and Backspace recovery to 12-digit commit verified" << std::endl;

        // 5g. Hard buffer cap (70 chars > 64) blocks both Space and Return from committing truncated string
        [mockClient reset];
        TEST_ASSERT([controller inputText:@"v" client:mockClient] == YES);
        for (int i = 0; i < 69; ++i) {
            TEST_ASSERT([controller inputText:@"8" client:mockClient] == YES);
        }
        TEST_ASSERT([CandidatePanelController shared].isVisible == YES);
        TEST_ASSERT([CandidatePanelController shared].lastCandidates.count == 0);
        TEST_ASSERT([[CandidatePanelController shared].lastNotice containsString:@"超出数值范围"]);
        TEST_ASSERT([controller inputText:@" " client:mockClient] == YES);
        TEST_ASSERT([controller didCommandBySelector:@selector(insertNewline:) client:mockClient] == YES);
        TEST_ASSERT(mockClient.committedBuffer.length == 0);
        TEST_ASSERT([controller didCommandBySelector:@selector(cancelOperation:) client:mockClient] == YES);
        std::cout << "[PASS] 70-char hard buffer cap overflow blocked both Space and Return truncation" << std::endl;

        // 5h. P2 regression: headless empty-composition cancelOperation: / selectors / lifecycle must never SIGSEGV
        TEST_ASSERT([mockClient.markedText isEqualToString:@""]);
        TEST_ASSERT([controller didCommandBySelector:@selector(cancelOperation:) client:mockClient] == NO);
        TEST_ASSERT([controller didCommandBySelector:@selector(cancelOperation:) client:mockClient] == NO);
        TEST_ASSERT([controller didCommandBySelector:@selector(deleteBackward:) client:mockClient] == NO);
        TEST_ASSERT([controller didCommandBySelector:@selector(moveDown:) client:mockClient] == NO);
        [controller activateServer:mockClient];
        [controller deactivateServer:mockClient];
        std::cout << "[PASS] Headless empty-composition cancelOperation: and server lifecycle verified without crash" << std::endl;

        // 5i. P2 regression: normal (non-overflow) input preserves original pass-through behavior on 0-candidate Space and out-of-range digit
        [mockClient reset];
        [bridge setMixedInputEnabled:NO];
        for (NSString *key in @[@"z", @"z", @"z", @"z"]) {
            TEST_ASSERT([controller inputText:key client:mockClient] == YES);
        }
        TEST_ASSERT([mockClient.markedText isEqualToString:@"zzzz"]);
        // Zero normal candidates without overflow -> Space returns NO (pass-through preserved)
        TEST_ASSERT([controller inputText:@" " client:mockClient] == NO);
        TEST_ASSERT([controller didCommandBySelector:@selector(cancelOperation:) client:mockClient] == YES);

        [mockClient reset];
        for (NSString *key in @[@"a", @"a", @"a", @"a"]) {
            TEST_ASSERT([controller inputText:key client:mockClient] == YES);
        }
        // 'aaaa' in pure Wubi has fewer than 9 candidates -> pressing '9' returns NO (pass-through preserved)
        TEST_ASSERT([CandidatePanelController shared].lastCandidates.count > 0 &&
                    [CandidatePanelController shared].lastCandidates.count < 9);
        TEST_ASSERT([controller inputText:@"9" client:mockClient] == NO);
        TEST_ASSERT([controller didCommandBySelector:@selector(cancelOperation:) client:mockClient] == YES);
        [bridge setMixedInputEnabled:YES];
        std::cout << "[PASS] Normal non-overflow input Space and out-of-range digit pass-through preserved" << std::endl;

        // 6. Policy switching
        [bridge setPrimaryScheme:@"pinyin"];
        TEST_ASSERT([[bridge primaryScheme] isEqualToString:@"pinyin"]);
        NSArray<ImeCandidate *> *pyCands = [bridge queryCoordinatorWithCode:@"nihao"];
        TEST_ASSERT(pyCands.count > 0);
        TEST_ASSERT([pyCands[0].text isEqualToString:@"你好"]);
        std::cout << "[PASS] Primary scheme switch to pinyin verified ('nihao' -> '你好')" << std::endl;

        // 7. Shuangpin layout switching
        [bridge setPrimaryScheme:@"shuangpin"];
        [bridge setShuangpinLayout:@"natural"];
        TEST_ASSERT([[bridge shuangpinLayout] isEqualToString:@"natural"]);
        NSArray<ImeCandidate *> *spCands = [bridge queryCoordinatorWithCode:@"vi"];
        TEST_ASSERT(spCands.count > 0);
        std::cout << "[PASS] Shuangpin query verified ('vi' -> '" << [spCands[0].text UTF8String] << "')" << std::endl;

        // 8. Wordbook management
        NSString *eid = [bridge addUserEntryWithText:@"人人输入法" scheme:@"wubi" code:@"ffff"];
        TEST_ASSERT(eid.length > 0);
        NSArray<ImeUserEntry *> *entries = [bridge allUserEntries];
        BOOL found = NO;
        for (ImeUserEntry *e in entries) {
            if ([e.text isEqualToString:@"人人输入法"] && [e.code isEqualToString:@"ffff"]) {
                found = YES;
                break;
            }
        }
        TEST_ASSERT(found);
        std::cout << "[PASS] User custom wordbook addition verified ('人人输入法')" << std::endl;

        TEST_ASSERT([bridge deleteUserEntryWithId:eid]);
        std::cout << "[PASS] User custom wordbook deletion verified" << std::endl;

        // 9. Statistics
        ImeStatistics *stats = [bridge statistics];
        TEST_ASSERT(stats.wubiCount > 100000);
        TEST_ASSERT(stats.pinyinCount > 50000);
        std::cout << "[PASS] Statistics verified (Wubi: " << stats.wubiCount << ", Pinyin: " << stats.pinyinCount << ")" << std::endl;

        // 10. Backup export / import
        NSString *exportPath = [tempDir stringByAppendingPathComponent:@"mac_test_export.json"];
        NSError *expErr = nil;
        TEST_ASSERT([bridge exportDataToPath:exportPath error:&expErr]);
        std::cout << "[PASS] Data export verified (JSON created at " << [exportPath UTF8String] << ")" << std::endl;

        NSError *impErr = nil;
        TEST_ASSERT([bridge importDataFromPath:exportPath replaceMode:NO error:&impErr]);
        std::cout << "[PASS] Data import verified" << std::endl;

        [[NSFileManager defaultManager] removeItemAtPath:testDbPath error:nil];
        [[NSFileManager defaultManager] removeItemAtPath:exportPath error:nil];

        std::cout << "=== ALL macOS ImeBridge Feature & Policy Verifications PASSED! ===" << std::endl;
    }
    return 0;
}
