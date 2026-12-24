// What hangs in the air (volume.rs): not here yet, so a picture that has any is the processor's.

/// How much of a light gets from one end to the other.
fn air_lets(o: vec3f, d: vec3f, far: f32) -> f32 { return 1.; }

/// What the path meets in the air before `far`: it is dimmed by it, and given its light.
fn air_met(far: f32) {}

fn fire_worth(at: u32, p: vec3f, n: vec4f) -> f32 { return 0.; }
fn fire_aim(at: u32, p: vec3f, u: vec2f) -> Aim { var o: Aim; return o; }
