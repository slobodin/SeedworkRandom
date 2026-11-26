// Copyright (c) Mistfly Games. All Rights Reserved.

#include "Random.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/ObjectAndNameAsStringProxyArchive.h"
#include "Tests/EnsureScope.h"
#include <cmath>

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeedworkScalarRangesTest, "SeedworkRandom.ScalarRanges",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeedworkScalarRangesTest::RunTest(const FString&)
{
    auto random = URandom::Make(42, 54);
    const FInt32Interval interval(-4, -3);
    TestEqual(TEXT("Integer interval includes upper endpoint"), random->IntegerInRange(interval), -3);
    TestEqual(TEXT("Integer interval includes lower endpoint"), random->IntegerInRange(interval), -4);
    TestEqual(TEXT("Singleton at maximum int32"), random->IntegerInRange(MAX_int32, MAX_int32), MAX_int32);

    // For seed 42, stream 54, PCG starts with 0xa15c02b7, 0x7b47f409.
    // The first word is rejected for a bound of 2^31 + 1. The second maps to -1113327100.
    TestEqual(TEXT("Full signed range uses a whole PCG word"), URandom::Make(42, 54)->IntegerInRange(MIN_int32, MAX_int32),
        static_cast<int32>(0xa15c02b7u));
    TestEqual(TEXT("Wide range retries a biased draw"), URandom::Make(42, 54)->IntegerInRange(MIN_int32, 0), -1113327100);
    TestEqual(TEXT("Double uses all 53 bits from the reference draws"), URandom::Make(42, 54)->Double(), 0x1.42b8056ef68fep-1, 0.0);

    const double adjacent = std::nextafter(1.0, 2.0);
    TestEqual(TEXT("Rounding keeps the upper endpoint excluded"), URandom::Make(42, 54)->DoubleInRange(1.0, adjacent), 1.0, 0.0);
    TestEqual(TEXT("Singleton double range"), random->DoubleInRange(-3.0, -3.0), -3.0, 0.0);

    auto ordered = URandom::Make(17);
    const int32 expectedInt = ordered->IntegerInRange(-7, 9);
    const double expectedDouble = ordered->DoubleInRange(-7.5, 2.5);
    {
        auto reversed = URandom::Make(17);
        FEnsureScope expectedReversedBounds;
        TestEqual(TEXT("Reversed integer endpoints are swapped"), reversed->IntegerInRange(9, -7), expectedInt);
        TestEqual(TEXT("Reversed double endpoints are swapped"), reversed->DoubleInRange(2.5, -7.5), expectedDouble, 0.0);
    }

    auto booleans = URandom::Make(42, 54);
    TestTrue(TEXT("First reference boolean"), booleans->Bool());
    TestFalse(TEXT("Second reference boolean"), booleans->Bool());
    TestFalse(TEXT("Zero probability is always false"), booleans->BoolWithWeight(0.0));
    TestTrue(TEXT("Unit probability is always true"), booleans->BoolWithWeight(1.0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeedworkDistributionsTest, "SeedworkRandom.Distributions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeedworkDistributionsTest::RunTest(const FString&)
{
    auto random = URandom::Make(12345, 7);
    TestEqual(TEXT("Zero standard deviation returns the mean"), random->NormalDistribution(3.0, 0.0), 3.0, 0.0);

    constexpr int32 sampleCount = 4096;
    double normalSum = 0.0;
    double normalSquareSum = 0.0;
    double exponentialSum = 0.0;
    int32 exponentialAboveOne = 0;
    int32 trueCount = 0;
    for (int32 i = 0; i < sampleCount; ++i)
    {
        const double normal = random->NormalDistribution(3.0, 2.0);
        normalSum += normal;
        normalSquareSum += normal * normal;

        const double exponential = random->ExponentialDistribution(2.0);
        if (!TestTrue(TEXT("Exponential sample is nonnegative and finite"), exponential >= 0.0 && FMath::IsFinite(exponential)))
        {
            return false;
        }
        exponentialSum += exponential;
        exponentialAboveOne += exponential > 1.0;
        trueCount += random->BoolWithWeight(0.25);
    }

    const double normalMean = normalSum / sampleCount;
    TestEqual(TEXT("Normal mean"), normalMean, 3.0, 0.12);
    TestEqual(TEXT("Normal variance"), normalSquareSum / sampleCount - normalMean * normalMean, 4.0, 0.4);
    TestEqual(TEXT("Exponential mean for rate 2"), exponentialSum / sampleCount, 0.5, 0.04);
    TestEqual(TEXT("Exponential probability above 1"), static_cast<double>(exponentialAboveOne) / sampleCount, FMath::Exp(-2.0), 0.025);
    TestEqual(TEXT("Weighted boolean frequency"), static_cast<double>(trueCount) / sampleCount, 0.25, 0.04);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeedworkRandomGeometryTest, "SeedworkRandom.Geometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeedworkRandomGeometryTest::RunTest(const FString&)
{
    auto random = URandom::Make(12345);
    const FVector direction(2.0, -3.0, 4.0);
    const FVector axis = direction.GetSafeNormal();
    constexpr double halfAngle = 0.4;
    TestEqual(TEXT("Zero-angle cone returns the normalized axis"), random->VectorInCone(direction, 0.0), axis);
    TestEqual(TEXT("Zero direction returns zero"), random->VectorInCone(FVector::ZeroVector, halfAngle), FVector::ZeroVector);

    const FBox box(FVector(-10.0, 20.0, 3.0), FVector(-2.0, 35.0, 4.0));
    auto reference = URandom::Make(17);
    const FVector expectedPoint{
        reference->DoubleInRange(box.Min.X, box.Max.X),
        reference->DoubleInRange(box.Min.Y, box.Max.Y),
        reference->DoubleInRange(box.Min.Z, box.Max.Z)
    };
    TestEqual(TEXT("Box samples each axis from its own bounds"), URandom::Make(17)->PointInBox(box), expectedPoint);
    TestEqual(TEXT("Center and half-size give the same box sample"),
        URandom::Make(17)->PointInBox(box.GetCenter(), box.GetExtent()), expectedPoint);

    FVector directionSum = FVector::ZeroVector;
    bool bReachedOuterCone = false;
    constexpr int32 sampleCount = 128;
    for (int32 i = 0; i < sampleCount; ++i)
    {
        const FVector sphere = random->Vector();
        const FVector cone = random->VectorInCone(direction, halfAngle);
        const double cosine = FVector::DotProduct(cone, axis);
        TestEqual(TEXT("Sphere direction has unit length"), sphere.SizeSquared(), 1.0, 1e-10);
        TestEqual(TEXT("Cone direction has unit length"), cone.SizeSquared(), 1.0, 1e-10);
        TestTrue(TEXT("Cone direction stays within the half-angle"), cosine >= FMath::Cos(halfAngle) - 1e-12);
        TestTrue(TEXT("Sample lies in the offset box"), box.IsInsideOrOn(random->PointInBox(box)));
        directionSum += sphere;
        bReachedOuterCone |= cosine < FMath::Cos(halfAngle / 2.0);
    }
    TestTrue(TEXT("Sphere directions are centered on the origin"), directionSum.Size() / sampleCount < 0.25);
    TestTrue(TEXT("Cone samples extend beyond half the requested angle"), bReachedOuterCone);

    const FRotator flat = random->Rotator();
    TestEqual(TEXT("Default rotation has zero roll"), flat.Roll, 0.0, 0.0);
    TestTrue(TEXT("Pitch and yaw are in degrees"), FMath::IsWithin(flat.Pitch, 0.0, 360.0) && FMath::IsWithin(flat.Yaw, 0.0, 360.0));
    const double roll = random->Rotator(true).Roll;
    TestTrue(TEXT("This seed samples roll when enabled"), roll > 0.0 && roll < 360.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeedworkRandomSaveGameTest, "SeedworkRandom.SaveGame",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeedworkRandomSaveGameTest::RunTest(const FString&)
{
    constexpr uint64 seed = 0xfedcba9876543210ull;
    auto original = URandom::Make(seed, 0x123456789abcdef0ull);
    original->NormalDistribution();

    TArray<uint8> bytes;
    {
        FMemoryWriter writer(bytes, true);
        FObjectAndNameAsStringProxyArchive archive(writer, false);
        archive.ArIsSaveGame = true;
        original->Serialize(archive);
    }

    auto restored = URandom::Make(1, 2);
    FMemoryReader reader(bytes, true);
    FObjectAndNameAsStringProxyArchive archive(reader, false);
    archive.ArIsSaveGame = true;
    restored->Serialize(archive);

    TestEqual(TEXT("Save game restores the initial seed"), restored->GetSeed(), seed);
    for (int32 i = 0; i < 8; ++i)
    {
        TestEqual(FString::Printf(TEXT("Resumed normal draw %d"), i), restored->NormalDistribution(), original->NormalDistribution(), 0.0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSeedworkSharedGeneratorTest, "SeedworkRandom.SharedGenerator",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSeedworkSharedGeneratorTest::RunTest(const FString&)
{
    auto shared = URandom::K2_Shared();
    return TestTrue(TEXT("The shared generator is valid"), IsValid(shared))
        && TestTrue(TEXT("Blueprint and C++ share the same generator"), shared == &URandom::Shared());
}

#endif
