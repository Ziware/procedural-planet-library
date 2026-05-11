#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PlanetDebugHUD.generated.h"

class ACubePlanet;

UCLASS()
class PLANETVIEWER_API APlanetDebugHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

protected:
	UPROPERTY(EditAnywhere, Category = "Planet|DebugLegend")
	FVector2D LegendPosition = FVector2D(50.f, 50.f);

	UPROPERTY(EditAnywhere, Category = "Planet|DebugLegend")
	FVector2D LegendSize = FVector2D(320.f, 24.f);

	UPROPERTY(EditAnywhere, Category = "Planet|DebugLegend")
	FLinearColor LegendBackgroundColor = FLinearColor(0.f, 0.f, 0.f, 0.5f);

	UPROPERTY(EditAnywhere, Category = "Planet|DebugLegend")
	FLinearColor LegendTextColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, Category = "Planet|DebugLegend")
	int32 GradientSteps = 96;

	UPROPERTY(EditAnywhere, Category = "Planet|DebugLegend")
	bool bDrawMidValue = true;

private:
	ACubePlanet* FindPlanet() const;

	FLinearColor SampleGradient(const TArray<FLinearColor>& Stops, float T) const;
	void DrawLegend(class ACubePlanet* Planet);
};
