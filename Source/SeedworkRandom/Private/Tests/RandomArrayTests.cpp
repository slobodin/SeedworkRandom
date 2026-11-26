// Copyright (c) Mistfly Games. All Rights Reserved.

#include "Random.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/Compare.h"
#include "Misc/AutomationTest.h"
#include "Templates/Sorting.h"
#include "Tests/EnsureScope.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeedworkArrayElementTest, "SeedworkRandom.ArrayElement",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeedworkArrayElementTest::RunTest(const FString&)
{
    auto random = URandom::Make(42, 54);
    const TArray<FString, TInlineAllocator<2>> names = {TEXT("Ash"), TEXT("Oak")};
    const TConstArrayView<FString> view(names);
    const TArrayRange<const FString> range(names.GetData(), names.Num());
    constexpr double weights[] = {0.0, 1.0};

    static_assert(std::is_same_v<decltype(random->ArrayElement(view)), FString>);
    static_assert(std::is_same_v<decltype(random->ArrayElementWithProbability(view, weights)), FString>);

    TestEqual(TEXT("Inline array can select its last element"), random->ArrayElement(names), names[1]);
    TestEqual(TEXT("Range without ElementType can select its first element"), random->ArrayElement(range), names[0]);
    TestEqual(TEXT("Weighted pick from a const view"), random->ArrayElementWithProbability(view, weights), names[1]);
    TestEqual(TEXT("Weighted pick accepts a range without ElementType"), random->ArrayElementWithProbability(range, weights), names[1]);
    TestTrue(TEXT("Empty view returns a default string"), random->ArrayElement(TConstArrayView<FString>()).IsEmpty());

    const TCHAR* const labels[] = {TEXT("Ash")};
    static_assert(std::is_same_v<decltype(random->ArrayElement(labels)), const TCHAR*>);
    TestEqual(TEXT("C array preserves its pointer element"), random->ArrayElement(labels), labels[0]);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeedworkWeightedSelectionTest, "SeedworkRandom.WeightedSelection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeedworkWeightedSelectionTest::RunTest(const FString&)
{
    auto random = URandom::Make(42, 54);
    auto reference = URandom::Make(42, 54);
    constexpr int32 items[] = {11, 22, 33, 44, 55};
    constexpr double weights[] = {-2.0, 2.0, 0.0, 6.0, 0.0};
    for (int32 i = 0; i < 32; ++i)
    {
        const int32 expected = reference->Double() < 0.25 ? 22 : 44;
        TestEqual(FString::Printf(TEXT("Relative weights on draw %d"), i), random->ArrayElementWithProbability(items, weights), expected);
    }

    // Place the next draw exactly on the boundary between the two positive weights.
    const double boundary = reference->Double();
    const double boundaryWeights[] = {boundary, 0.0, 1.0 - boundary, 0.0, 0.0};
    TestEqual(TEXT("Boundary draw selects the next positive weight"), random->ArrayElementWithProbability(items, boundaryWeights), 33);

    constexpr double nonpositive[] = {0.0, -1.0, 0.0, -2.0, 0.0};
    TestEqual(TEXT("No positive weight returns a default element"), random->ArrayElementWithProbability(items, nonpositive), 0);
    TestEqual(TEXT("Empty weighted range returns a default element"),
        random->ArrayElementWithProbability(TConstArrayView<int32>(), TConstArrayView<double>()), 0);
    {
        FEnsureScope expectedMismatch;
        TestEqual(TEXT("Mismatched counts return a default element"),
            random->ArrayElementWithProbability(items, MakeArrayView(weights).Left(2)), 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeedworkNormalizeProbabilitiesTest, "SeedworkRandom.NormalizeProbabilities",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeedworkNormalizeProbabilitiesTest::RunTest(const FString&)
{
    double weights[] = {0.0, 2.0, 6.0};
    URandom::NormalizeProbabilities(weights);
    constexpr double expected[] = {0.0, 0.25, 0.75};
    TestTrue(TEXT("Normalization preserves relative weights and zeroes"), Algo::Compare(weights, expected));

    double zeroes[] = {0.0, 0.0};
    URandom::NormalizeProbabilities(zeroes);
    TestTrue(TEXT("All-zero weights stay zero"), zeroes[0] == 0.0 && zeroes[1] == 0.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeedworkShuffleTest, "SeedworkRandom.Shuffle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeedworkShuffleTest::RunTest(const FString&)
{
    const TArray<int32> original = {-1, 1, 2, 2, 3, 9};
    auto items = original;
    const auto middle = MakeArrayView(items).Slice(1, 4);
    auto random = URandom::Make(42, 54);
    random->ShuffleArray(TArrayView<int32>());
    random->ShuffleArray(MakeArrayView(items).Left(1));
    random->ShuffleArray(middle);

    int32 replay[] = {1, 2, 2, 3};
    URandom::Make(42, 54)->ShuffleArray(replay);
    TestTrue(TEXT("Same seed replays the slice shuffle on a C array"), Algo::Compare(middle, replay));
    TestTrue(TEXT("This seed reorders the slice"), items != original);
    TestEqual(TEXT("Element before the slice"), items[0], original[0]);
    TestEqual(TEXT("Element after the slice"), items.Last(), original.Last());
    items.Sort();
    TestTrue(TEXT("Shuffling preserves all elements including duplicates"), items == original);
    return true;
}

#endif
