// Copyright (c) Mistfly Games. All Rights Reserved.

#pragma once

#include "UObject/Object.h"
#include "Math/Interval.h"
#include "Traits/ElementType.h"
#include "Pcg32Engine.h"
#include "Random.generated.h"

/**
 * Wrapper over PCG-XSH-RR 64/32 random generator. See Pcg32Engine.h
 * Not a UObject, so any thread can use it.
 */
struct SEEDWORKRANDOM_API FRandom
{
    FRandom() = default;

    explicit FRandom(uint64 seed, uint64 stream = 0)
        : Rng(seed, stream)
    {
    }

    uint64 GetSeed() const { return Rng.GetSeed(); }

    /** Random int in a closed interval [a..b] (uniform) */
    int32 IntegerInRange(int32 a, int32 b);

    /** Random int in a closed interval [a..b] (uniform) */
    int32 IntegerInRange(const FInt32Interval& range)
    {
        return IntegerInRange(range.Min, range.Max);
    }

    /** Random double in range [a..b) (uniform) */
    double DoubleInRange(double a, double b);

    /** Random double in range [0..1) (uniform) */
    double Double();

    /** Values near the mean are the most likely. Standard deviation affects the dispersion of generated values from the mean. */
    double NormalDistribution(double mean = 0.0, double stddev = 0.2);

    double ExponentialDistribution(double lambda = 1.0);

    /** Returns true with the probability weight, which is in [0..1]. */
    bool BoolWithWeight(double weight);

    bool Bool();

    /** Random unit vector. */
    FVector Vector();

    /** Random unit vector, uniform over the cone around dir. */
    FVector VectorInCone(const FVector& dir, double coneHalfAngleRad);

    FRotator Rotator(bool bRoll = false);

    FVector PointInBox(const FBox& box);

    FVector PointInBox(const FVector& center, const FVector& halfSize);

    /** The ranges below are any contiguous container: a TArray with any allocator, an array view or a C array. */
    template<typename TRange>
    auto ArrayElement(const TRange& range)
        -> std::remove_cv_t<TElementType_T<decltype(MakeArrayView(range))>>
    {
        const auto arr = MakeArrayView(range);
        if (arr.Num() > 0)
        {
            int32 idx = IntegerInRange(0, arr.Num() - 1);
            return arr[idx];
        }

        return {};
    }

    /**
     * Picks an element with a chance proportional to its probability. The probabilities don't need to sum to 1.
     * Elements with a probability of 0 or less are never picked. If no probability is positive, returns a default value,
     * the same as ArrayElement for an empty array.
     */
    template<typename TRange>
    auto ArrayElementWithProbability(const TRange& range, TConstArrayView<double> probabilities)
        -> std::remove_cv_t<TElementType_T<decltype(MakeArrayView(range))>>
    {
        const auto targetArray = MakeArrayView(range);
        if (!ensure(targetArray.Num() == probabilities.Num()))
        {
            return {};
        }

        double total = 0.0;
        for (double probability : probabilities)
        {
            if (probability > 0.0)
            {
                total += probability;
            }
        }

        if (total <= 0.0)
        {
            return {};
        }

        // Rounding can leave the remainder slightly above 0 after the last subtraction,
        // so the last element with a positive probability is the fallback.
        double remainder = Double() * total;
        int32 pickedIndex = INDEX_NONE;
        for (int32 i = 0; i < probabilities.Num(); i++)
        {
            if (probabilities[i] > 0.0)
            {
                pickedIndex = i;
                remainder -= probabilities[i];
                if (remainder < 0.0)
                {
                    break;
                }
            }
        }

        return targetArray[pickedIndex];
    }

    template<typename TRange>
    void ShuffleArray(TRange&& range)
    {
        const auto input = MakeArrayView(range);
        for (int32 idx = input.Num() - 1; idx > 0; idx--)
        {
            int32 replaceIdx = IntegerInRange(0, idx);
            Swap(input[replaceIdx], input[idx]);
        }
    }

    static void NormalizeProbabilities(TArrayView<double> probabilities);

    friend SEEDWORKRANDOM_API FArchive& operator<<(FArchive& ar, FRandom& random);

private:
    FPcg32Engine Rng;
};

/**
 * FRandom for Blueprints: create it on the game thread only.
 */
UCLASS(BlueprintType)
class SEEDWORKRANDOM_API URandom : public UObject
{
    GENERATED_BODY()

public:
    virtual void Serialize(FArchive& ar) override;

    uint64 GetSeed() const { return Random.GetSeed(); }

    /** Random int in a closed interval [a..b] (uniform) */
    UFUNCTION(BlueprintCallable)
    int32 IntegerInRange(int32 a, int32 b) { return Random.IntegerInRange(a, b); }

    int32 IntegerInRange(const FInt32Interval& range) { return Random.IntegerInRange(range); }

    /** Random double in range [a..b) (uniform) */
    UFUNCTION(BlueprintCallable)
    double DoubleInRange(double a, double b) { return Random.DoubleInRange(a, b); }

    /** Random double in range [0..1) (uniform) */
    UFUNCTION(BlueprintCallable)
    double Double() { return Random.Double(); }

    /** Values near the mean are the most likely. Standard deviation affects the dispersion of generated values from the mean. */
    UFUNCTION(BlueprintCallable)
    double NormalDistribution(double mean = 0.0, double stddev = 0.2) { return Random.NormalDistribution(mean, stddev); }

    UFUNCTION(BlueprintCallable)
    double ExponentialDistribution(double lambda = 1.0) { return Random.ExponentialDistribution(lambda); }

    /** Returns true with the probability weight, which is in [0..1]. */
    UFUNCTION(BlueprintCallable)
    bool BoolWithWeight(double weight) { return Random.BoolWithWeight(weight); }

    UFUNCTION(BlueprintCallable)
    bool Bool() { return Random.Bool(); }

    /** Random unit vector. */
    UFUNCTION(BlueprintCallable)
    FVector Vector() { return Random.Vector(); }

    /** Random unit vector, uniform over the cone around dir. */
    UFUNCTION(BlueprintCallable)
    FVector VectorInCone(const FVector& dir, double coneHalfAngleRad) { return Random.VectorInCone(dir, coneHalfAngleRad); }

    UFUNCTION(BlueprintCallable)
    FRotator Rotator(bool bRoll = false) { return Random.Rotator(bRoll); }

    UFUNCTION(BlueprintCallable)
    FVector PointInBox(const FBox& box) { return Random.PointInBox(box); }

    FVector PointInBox(const FVector& center, const FVector& halfSize) { return Random.PointInBox(center, halfSize); }

    template<typename TRange>
    auto ArrayElement(const TRange& range)
    {
        return Random.ArrayElement(range);
    }

    template<typename TRange>
    auto ArrayElementWithProbability(const TRange& range, TConstArrayView<double> probabilities)
    {
        return Random.ArrayElementWithProbability(range, probabilities);
    }

    template<typename TRange>
    void ShuffleArray(TRange&& range)
    {
        Random.ShuffleArray(Forward<TRange>(range));
    }

    /** NOTE: This is not thread safe! */
    UFUNCTION(BlueprintPure, meta = (DisplayName = "GetSharedRandom", ScriptName = "GetSharedRandom"))
    static URandom* K2_Shared();

    static URandom& Shared();

    static URandom* Make(uint64 seed, uint64 stream = 0)
    {
        auto random = NewObject<URandom>();
        random->Random = FRandom(seed, stream);
        return random;
    }

private:
    FRandom Random;
};
