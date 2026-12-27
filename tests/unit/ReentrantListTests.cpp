/**
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <oneplay/Base.h>
#include <oneplay/utils/ReentrantList.h>

#include <vector>

#include "TestSupport.h"

using OnePlay::Utils::ReentrantList;

TEST(ReentrantList, VisitsEntriesInTheOrderTheyWereAdded) {
    ReentrantList<int> list;
    list.add(1);
    list.add(2);
    list.add(3);

    std::vector<int> seen;
    list.forEach([&seen](int value) {
        seen.push_back(value);
    });
    EXPECT_EQ(seen, (std::vector<int>{1, 2, 3}));
    EXPECT_EQ(list.size(), 3U);
}

TEST(ReentrantList, AnEntryRemovedWhileTheListIsWalkedIsNotVisitedAndIsGoneAfterwards) {
    ReentrantList<int> list;
    list.add(1);
    list.add(2);
    list.add(3);

    std::vector<int> seen;
    list.forEach([&](int value) {
        seen.push_back(value);
        if (value == 1) {
            list.remove(1);  // itself
            list.remove(3);  // one not reached yet
        }
    });
    EXPECT_EQ(seen, (std::vector<int>{1, 2}));
    EXPECT_EQ(list.size(), 1U);

    seen.clear();
    list.forEach([&seen](int value) {
        seen.push_back(value);
    });
    EXPECT_EQ(seen, (std::vector<int>{2}));
}

TEST(ReentrantList, AnEntryAddedWhileTheListIsWalkedIsVisitedFromTheNextWalkOn) {
    ReentrantList<int> list;
    list.add(1);

    std::vector<int> seen;
    list.forEach([&](int value) {
        seen.push_back(value);
        // Enough entries to make the vector move them in memory.
        for (int i = 10; i < 50; ++i)
            list.add(i);
    });
    EXPECT_EQ(seen, (std::vector<int>{1}));
    EXPECT_EQ(list.size(), 41U);
}

TEST(ReentrantList, WalksCanNestAndRemovalsWaitForTheOutermostWalk) {
    ReentrantList<int> list;
    list.add(1);
    list.add(2);

    int innerWalks = 0;
    list.forEach([&](int outer) {
        list.forEach([&](int inner) {
            ++innerWalks;
            if (outer == 1 && inner == 2)
                list.remove(2);
        });
    });
    // Outer 1 walks 1 and 2 (removing 2); outer 2 is then skipped.
    EXPECT_EQ(innerWalks, 2);
    EXPECT_EQ(list.size(), 1U);
}

TEST(ReentrantList, ForEachWhileStopsWhenAskedAndWalksBackwardOnRequest) {
    ReentrantList<int> list;
    for (int i = 1; i <= 4; ++i)
        list.add(i);

    std::vector<int> seen;
    const bool completed = list.forEachWhile([&seen](int value) {
        seen.push_back(value);
        return value < 2;
    });
    EXPECT_FALSE(completed);
    EXPECT_EQ(seen, (std::vector<int>{1, 2}));

    seen.clear();
    EXPECT_TRUE(list.forEachWhile(
        [&seen](int value) {
            seen.push_back(value);
            return true;
        },
        ReentrantList<int>::Order::Backward));
    EXPECT_EQ(seen, (std::vector<int>{4, 3, 2, 1}));
}
