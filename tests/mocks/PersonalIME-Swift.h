#pragma once

#import <Cocoa/Cocoa.h>

NS_ASSUME_NONNULL_BEGIN

@protocol CandidatePanelDelegate
- (void)candidatePanelDidSelectWithIndexOnPage:(NSInteger)indexOnPage;
- (void)candidatePanelDidHoverWithIndexOnPage:(NSInteger)indexOnPage;
- (void)candidatePanelDidPageWithDelta:(NSInteger)delta;
- (void)candidatePanelDidOpenSettings;
@end

@interface CandidatePanelController : NSObject
@property (nonatomic, class, readonly, strong) CandidatePanelController *shared;
@property (nonatomic, weak, nullable) id<CandidatePanelDelegate> delegate;

// Inspection properties for headless tests
@property (nonatomic, assign, readonly) BOOL isVisible;
@property (nonatomic, copy, readonly) NSArray<NSString *> *lastCandidates;
@property (nonatomic, assign, readonly) NSInteger lastSelectedIndex;
@property (nonatomic, copy, readonly, nullable) NSString *lastNotice;

- (void)showCandidates:(NSArray<NSString *> *)candidates
          reverseCodes:(NSArray<NSString *> *)reverseCodes
              isPinned:(NSArray<NSNumber *> *)isPinned
         selectedIndex:(NSInteger)selectedIndex
                  page:(NSInteger)page
            totalPages:(NSInteger)totalPages
               atPoint:(CGPoint)point;
- (void)updateSelection:(NSInteger)index page:(NSInteger)page totalPages:(NSInteger)totalPages;
- (void)showNotice:(NSString *)text atPoint:(CGPoint)point;
- (void)hidePanel;
@end

@protocol SettingsDataSource
- (NSString *)getPrimaryScheme;
- (void)setPrimaryScheme:(NSString *)scheme;
- (NSString *)getShuangpinLayout;
- (void)setShuangpinLayout:(NSString *)layout;
- (BOOL)getMixedInputEnabled;
- (void)setMixedInputEnabled:(BOOL)enabled;
- (NSInteger)getPageSize;
- (void)setPageSize:(NSInteger)size;
- (NSInteger)getFallbackThreshold;
- (void)setFallbackThreshold:(NSInteger)threshold;
- (BOOL)getFrequencyEnabled;
- (void)setFrequencyEnabled:(BOOL)enabled;
- (BOOL)getLearningEnabled;
- (void)setLearningEnabled:(BOOL)enabled;
- (NSDictionary<NSString *, NSNumber *> *)getStatistics;
- (BOOL)resetLearningStats;
- (nullable NSString *)exportDataTo:(NSString *)path;
- (nullable NSString *)importDataFrom:(NSString *)path replace:(BOOL)replace;
- (NSArray<NSDictionary<NSString *, NSString *> *> *)allUserEntries;
- (nullable NSString *)addUserEntryWithText:(NSString *)text scheme:(NSString *)scheme code:(NSString *)code;
- (BOOL)deleteUserEntryWithId:(NSString *)entryId;
@end

@interface SettingsWindowController : NSObject
@property (nonatomic, class, readonly, strong) SettingsWindowController *shared;
@property (nonatomic, weak, nullable) id<SettingsDataSource> dataSource;
- (void)show;
@end

NS_ASSUME_NONNULL_END
