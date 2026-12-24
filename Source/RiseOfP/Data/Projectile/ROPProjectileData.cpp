#include "Data/Projectile/ROPProjectileData.h"

FROPHitCheckWorldShape FROPProjectileShape::BuildWorldShape(const FTransform& ProjectileTransform) const
{
    const FTransform BaseTransform(ProjectileTransform.GetRotation(), ProjectileTransform.GetLocation());
    const FTransform WorldTransform = FTransform(OffsetRotation, OffsetLocation) * BaseTransform;

    FROPHitCheckWorldShape Result;
    Result.ShapeType = ShapeType;
    Result.Center = WorldTransform.GetLocation();
    Result.Rotation = WorldTransform.GetRotation();
    Result.PointA = Result.Center;
    Result.PointB = Result.Center;

    if (EROPHitCheckShapeType::Sphere == ShapeType)
    {
        Result.Radius = FMath::Max(0.0f, SphereRadius);
    }
    else
    {
        Result.BoxHalfExtent = BoxHalfExtent.GetAbs();
    }

    return Result;
}