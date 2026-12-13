# 04. Vehicle Physics & Forza-Style "Simcade" Handling

## 1. Jolt Physics Vehicle Architecture
Use **Jolt Physics** (`JPH::VehicleConstraint` + `JPH::WheeledVehicleController`) running on a dedicated **120 Hz fixed-timestep** thread (`dt = 1.0 / 120.0`).
- **Decoupled Render Interpolation:** Store `PreviousTransform` and `CurrentTransform` for the chassis and all 4 wheels. On the render thread, interpolate using `alpha = accumulator / fixed_dt` so visuals stay smooth at 60/90/120 FPS.

## 2. "Simcade" Handling Model (Accessible yet Deep)
Forza Horizon's feel comes from realistic underlying suspension physics combined with subtle driver assists:
- **Suspension Tuning:** Individual spring stiffness, damping, anti-roll bars (sway bars), and suspension travel per axle to create visible weight transfer (nose dive on braking, squat on acceleration, body roll in corners).
- **Dynamic Tire Grip & Weather Coupling:**
  - Use a Pacejka-inspired longitudinal & lateral slip curve.
  - Dynamically scale tire peak friction by surface type (Asphalt = `1.0`, Wet Asphalt = `mix(1.0, 0.72, Global_Wetness)`, Gravel/Dirt = `0.65`, Grass = `0.45`).
- **Configurable Assists (Crucial for Mobile Touch/Gyro/Gamepad):**
  - Speed-sensitive steering filter (prevents twitchy steering at 250 km/h).
  - Counter-steer drift assist & optional ABS / Traction Control (TCS).
  - Low-speed angular damping to keep chassis stable over curbs.

## 3. Camera, Game Feel & Audio Hooks
- **Dynamic Chase Camera:** Spring-damped follow cam with speed-based FOV expansion (e.g., `60°` idle → `78°` at top speed), subtle lateral lag during drifts, and micro-shake on high-speed bumps or off-road surfaces.
- **Engine Audio:** Use `miniaudio` to pitch-shift and crossfade multi-RPM loop samples (Idle, Low, Mid, High, Redline) + separate turbo whine, gear-shift pop, wind rush, and tire-screech layers driven directly by wheel slip ratios.
