//! `kotlin.random.Random(seed: Long)`, bit for bit: the generator's picks are drawn from it, so a
//! seed the Kotlin app recorded (`programGenerationSeed`) gives the same draws here.
//!
//! Kotlin's seeded `Random` is `XorWowRandom(seed.toInt(), (seed shr 32).toInt())` (Marsaglia's
//! xorwow, kotlin-stdlib `XorWowRandom.kt`), and `nextDouble` is `doubleFromParts(nextBits(26),
//! nextBits(27))` from the base `Random`. The test vectors below came from kotlin-stdlib 2.4.21.

#[derive(Debug, Clone)]
pub struct KotlinRandom { x: i32, y: i32, z: i32, w: i32, v: i32, addend: i32 }

impl KotlinRandom {
    /// Kotlin `Random(seed)`.
    pub fn new(seed: i64) -> Self {
        let (s1, s2) = (seed as i32, (seed >> 32) as i32);
        let mut r = KotlinRandom { x: s1, y: s2, z: 0, w: 0, v: !s1, addend: (s1 << 10) ^ ((s2 as u32 >> 4) as i32) };
        // Kotlin's init block discards the first 64 values.
        for _ in 0..64 { r.next_int(); }
        r
    }

    pub fn next_int(&mut self) -> i32 {
        let mut t = self.x;
        t ^= (t as u32 >> 2) as i32;
        self.x = self.y;
        self.y = self.z;
        self.z = self.w;
        let v0 = self.v;
        self.w = v0;
        t = (t ^ (t << 1)) ^ v0 ^ (v0 << 4);
        self.v = t;
        self.addend = self.addend.wrapping_add(362437);
        t.wrapping_add(self.addend)
    }

    /// The upper `bit_count` bits of the next int (Kotlin `takeUpperBits`).
    pub fn next_bits(&mut self, bit_count: u32) -> i32 {
        ((self.next_int() as u32 >> (32 - bit_count)) as i32) & ((-(bit_count as i32)) >> 31)
    }

    /// A double in [0, 1).
    pub fn next_double(&mut self) -> f64 {
        let hi = self.next_bits(26) as i64;
        let lo = self.next_bits(27) as i64;
        ((hi << 27) + lo) as f64 / (1i64 << 53) as f64
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn matches_kotlin_stdlib() {
        // java -cp kotlin-stdlib-2.4.21.jar: Random(seed).nextDouble() ×3, then nextInt().
        let cases: [(i64, [f64; 3], i32); 5] = [
            (0, [0.54963315022148, 0.8488554755054833, 0.6591029791044284], 34307923),
            (1, [0.1397272444266996, 0.8772473577824259, 0.8739363143786573], -166807693),
            (42, [0.22631526597231777, 0.9049568172356872, 0.27072817312675046], -126744254),
            (-7, [0.11492016174825526, 0.716379680973135, 0.8363781826291893], 1349374500),
            (123456789012345, [0.47143816932458094, 0.1026340891850096, 0.9008489158449804], 2105322778),
        ];
        for (seed, doubles, int) in cases {
            let mut r = KotlinRandom::new(seed);
            for d in doubles { assert_eq!(r.next_double(), d, "seed {seed}"); }
            assert_eq!(r.next_int(), int, "seed {seed}");
        }
    }
}
