#include "ObjectViewerPawn.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "CubePlanet.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"


AObjectViewerPawn::AObjectViewerPawn()
{
    PrimaryActorTick.bCanEverTick = true;

    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Root);
}

void AObjectViewerPawn::BeginPlay()
{
    Super::BeginPlay();

    if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
    {
        if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
        {
            Subsystem->AddMappingContext(IMC, 0);
        }
    }

    if (InitialTarget)
    {
        SetTarget(InitialTarget);
        
        FVector UpDir = (GetActorLocation() - Target->GetActorLocation()).GetSafeNormal();
        
        ForwardDir = FVector::VectorPlaneProject(FVector::ForwardVector, UpDir).GetSafeNormal();
        
        if (ForwardDir.IsNearlyZero()) 
        {
            ForwardDir = FVector::VectorPlaneProject(FVector::RightVector, UpDir).GetSafeNormal();
        }

        Pitch = -80.f; 
    }
}


void AObjectViewerPawn::SetTarget(ACubePlanet* InTarget)
{
    Target = InTarget;
}

void AObjectViewerPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);

    if (UEnhancedInputComponent* EnhancedInputComponent = CastChecked<UEnhancedInputComponent>(PlayerInputComponent))
    {
        EnhancedInputComponent->BindAction(IA_Move, ETriggerEvent::Triggered, this, &AObjectViewerPawn::Move);
        EnhancedInputComponent->BindAction(IA_Look, ETriggerEvent::Triggered, this, &AObjectViewerPawn::Look);
        EnhancedInputComponent->BindAction(IA_Up, ETriggerEvent::Triggered, this, &AObjectViewerPawn::MoveUp);
        EnhancedInputComponent->BindAction(IA_Down, ETriggerEvent::Triggered, this, &AObjectViewerPawn::MoveDown);
    }
}

void AObjectViewerPawn::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    ApplyMovement(DeltaTime);
    ApplyRotation();

    PendingMoveInput = FVector::ZeroVector;
    PendingVerticalInput = 0.f;
}

void AObjectViewerPawn::Move(const FInputActionValue& Value)
{
    FVector2D MoveVal = Value.Get<FVector2D>();

    PendingMoveInput.X = MoveVal.X;
    PendingMoveInput.Y = MoveVal.Y;
}

void AObjectViewerPawn::Look(const FInputActionValue& Value)
{
    FVector2D LookVal = Value.Get<FVector2D>();

    Pitch = FMath::Clamp(Pitch + LookVal.Y * MouseSensitivity, PitchMin, PitchMax);

    if (FMath::Abs(LookVal.X) > 0.001f && Target.IsValid())
    {
        float YawAngle = LookVal.X * MouseSensitivity;
        FVector UpDir = (GetActorLocation() - Target->GetActorLocation()).GetSafeNormal();

        ForwardDir = ForwardDir.RotateAngleAxis(YawAngle, UpDir).GetSafeNormal();
    }
}

void AObjectViewerPawn::MoveUp(const FInputActionValue& Value)
{
    PendingVerticalInput += Value.Get<float>();
}

void AObjectViewerPawn::MoveDown(const FInputActionValue& Value)
{
    PendingVerticalInput -= Value.Get<float>();
}

void AObjectViewerPawn::ApplyMovement(float DeltaTime)
{
    if (!Target.IsValid()) return;

    FVector TargetLoc = Target->GetActorLocation();
    FVector CurrentLoc = GetActorLocation();
    
    FVector VectorToCenter = CurrentLoc - TargetLoc;
    float CurrentDistance = VectorToCenter.Size();
    FVector UpDir = VectorToCenter / CurrentDistance;

    float PlanetRadius = Target->GetRadius(); 
    float Altitude = CurrentDistance - PlanetRadius;

    FVector TargetInputVelocity = FVector(PendingMoveInput.X, PendingMoveInput.Y, PendingVerticalInput);
    CurrentVelocity = FMath::VInterpTo(CurrentVelocity, TargetInputVelocity, DeltaTime, Acceleration);

    FVector2D MoveVel(CurrentVelocity.X, CurrentVelocity.Y);
    if (!MoveVel.IsNearlyZero())
    {
        ForwardDir = FVector::VectorPlaneProject(ForwardDir, UpDir).GetSafeNormal();
        FVector RightDir = FVector::CrossProduct(UpDir, ForwardDir).GetSafeNormal();

        FVector MoveDir = (ForwardDir * MoveVel.Y + RightDir * MoveVel.X).GetSafeNormal();

        float SpeedFactor = FMath::Max(1.0f, Altitude / PlanetRadius * 5.0f); 
        float MoveDistance = MoveVel.Size() * MoveSpeed * SpeedFactor * DeltaTime;

        float Angle = MoveDistance / CurrentDistance;

        FVector RotationAxis = FVector::CrossProduct(UpDir, MoveDir).GetSafeNormal();
        FQuat MoveQuat(RotationAxis, Angle);

        VectorToCenter = MoveQuat * VectorToCenter;
        
        ForwardDir = MoveQuat * ForwardDir;
        
        UpDir = VectorToCenter.GetSafeNormal(); 
    }

    if (FMath::Abs(CurrentVelocity.Z) > 0.001f)
    {
        float AltSpeedFactor = FMath::Max(0.5f, Altitude / PlanetRadius * 3.0f);
        float HeightChange = CurrentVelocity.Z * VerticalSpeed * AltSpeedFactor * DeltaTime;

        CurrentDistance += HeightChange;

        CurrentDistance = FMath::Clamp(CurrentDistance, PlanetRadius + MinAltitude, PlanetRadius * MaxAltitudeCoef);
        
        VectorToCenter = UpDir * CurrentDistance;
    }

    SetActorLocation(TargetLoc + VectorToCenter);
}

void AObjectViewerPawn::ApplyRotation()
{
    if (!Target.IsValid()) return;

    FVector CurrentLoc = GetActorLocation();
    FVector UpDir = (CurrentLoc - Target->GetActorLocation()).GetSafeNormal();

    ForwardDir = FVector::VectorPlaneProject(ForwardDir, UpDir).GetSafeNormal();
    FRotator PawnBodyRotation = FRotationMatrix::MakeFromZX(UpDir, ForwardDir).Rotator();
    SetActorRotation(PawnBodyRotation);
    Camera->SetRelativeRotation(FRotator(Pitch, 0.0f, 0.0f));
}

