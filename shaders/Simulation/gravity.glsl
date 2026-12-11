uniform float gravityConstant = 1.0;
uniform float softeningSquared = 0.0001;

vec3 softenedAcceleration(vec3 displacement, float sourceMass) {
    float distanceSquared = dot(displacement, displacement) + softeningSquared;
    if (distanceSquared <= 0.0) return vec3(0.0);

    float inverseDistance = inversesqrt(distanceSquared);
    return displacement * (gravityConstant * sourceMass
        * inverseDistance * inverseDistance * inverseDistance);
}
