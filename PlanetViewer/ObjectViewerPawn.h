#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "InputActionValue.h"
#include "ObjectViewerPawn.generated.h"

class UCameraComponent;
class USceneComponent;
class ACubePlanet;
class UInputMappingContext;
class UInputAction;

UCLASS()
class PLANETVIEWER_API AObjectViewerPawn : public APawn
{
    GENERATED_BODY()

public:
    AObjectViewerPawn();

    virtual void Tick(float DeltaTime) override;
    virtual void BeginPlay() override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    void SetTarget(ACubePlanet* InTarget);

protected:

    UPROPERTY(VisibleAnywhere)
    USceneComponent* Root;

    UPROPERTY(VisibleAnywhere)
    UCameraComponent* Camera;

    UPROPERTY(EditInstanceOnly)
    ACubePlanet* InitialTarget;

    TWeakObjectPtr<ACubePlanet> Target;

    UPROPERTY(EditAnywhere, Category="Movement")
    float MoveSpeed = 100.f;

    UPROPERTY(EditAnywhere, Category="Movement")
    float VerticalSpeed = 100.f;

    UPROPERTY(EditAnywhere, Category="Movement")
    float Acceleration = 5.f;

    UPROPERTY(EditAnywhere, Category="Rotation")
    float MouseSensitivity = 0.5f;

    UPROPERTY(EditAnywhere, Category="Rotation")
    float PitchMin = -88.f;

    UPROPERTY(EditAnywhere, Category="Rotation")
    float PitchMax = 80.f;

    UPROPERTY(EditAnywhere, Category="Height")
    float MinAltitude = 0.f;

    UPROPERTY(EditAnywhere, Category="Height")
    float MaxAltitudeCoef = 6.f;

    UPROPERTY(EditDefaultsOnly)
    UInputMappingContext* IMC;

    UPROPERTY(EditDefaultsOnly)
    UInputAction* IA_Move;

    UPROPERTY(EditDefaultsOnly)
    UInputAction* IA_Look;

    UPROPERTY(EditDefaultsOnly)
    UInputAction* IA_Up;

    UPROPERTY(EditDefaultsOnly)
    UInputAction* IA_Down;

private:

    FVector CurrentVelocity = FVector::ZeroVector;

    float Yaw = 0.f;
    float Pitch = 0.f;
    FVector ForwardDir = FVector::ForwardVector; 

    bool bMouseCaptured = true;

    void Move(const FInputActionValue& Value);
    void Look(const FInputActionValue& Value);
    void MoveUp(const FInputActionValue& Value);
    void MoveDown(const FInputActionValue& Value);

    void ApplyMovement(float DeltaTime);
    void ApplyRotation();

    FVector PendingMoveInput = FVector::ZeroVector;
    float PendingVerticalInput = 0.f;
};