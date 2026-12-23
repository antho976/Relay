//! Four numbers worked on at once, for what is looked up a hundred million times: written out for
//! the processors where the compiler, left to itself, takes it apart. The same answers on any other.

#[cfg(target_arch = "x86_64")]
mod of {
    // SAFETY, for every `unsafe` here: these take and give plain numbers and need only SSE2, which each
    // x86-64 processor has; what is read is a whole array of four.
    use std::arch::x86_64::*;

    #[derive(Clone, Copy)]
    pub struct F4(__m128);

    impl F4 {
        #[inline(always)]
        pub fn of(a: &[f32; 4]) -> F4 {
            F4(unsafe { _mm_loadu_ps(a.as_ptr()) })
        }
        #[inline(always)]
        pub fn all(x: f32) -> F4 {
            F4(unsafe { _mm_set1_ps(x) })
        }
        #[inline(always)]
        pub fn to(self) -> [f32; 4] {
            let mut o = [0.; 4];
            unsafe { _mm_storeu_ps(o.as_mut_ptr(), self.0) };
            o
        }
        #[inline(always)]
        pub fn add(self, b: F4) -> F4 {
            F4(unsafe { _mm_add_ps(self.0, b.0) })
        }
        #[inline(always)]
        pub fn sub(self, b: F4) -> F4 {
            F4(unsafe { _mm_sub_ps(self.0, b.0) })
        }
        #[inline(always)]
        pub fn mul(self, b: F4) -> F4 {
            F4(unsafe { _mm_mul_ps(self.0, b.0) })
        }
        #[inline(always)]
        pub fn min(self, b: F4) -> F4 {
            F4(unsafe { _mm_min_ps(self.0, b.0) })
        }
        #[inline(always)]
        pub fn max(self, b: F4) -> F4 {
            F4(unsafe { _mm_max_ps(self.0, b.0) })
        }
        /// Whole parts, towards 0, and those as numbers again.
        #[inline(always)]
        pub fn whole(self) -> ([i32; 4], F4) {
            unsafe {
                let i = _mm_cvttps_epi32(self.0);
                let mut o = [0i32; 4];
                _mm_storeu_si128(o.as_mut_ptr().cast(), i);
                (o, F4(_mm_cvtepi32_ps(i)))
            }
        }
    }
}

#[cfg(not(target_arch = "x86_64"))]
mod of {
    #[derive(Clone, Copy)]
    pub struct F4([f32; 4]);

    impl F4 {
        #[inline(always)]
        fn by(self, b: F4, f: impl Fn(f32, f32) -> f32) -> F4 {
            F4(std::array::from_fn(|k| f(self.0[k], b.0[k])))
        }
        #[inline(always)]
        pub fn of(a: &[f32; 4]) -> F4 {
            F4(*a)
        }
        #[inline(always)]
        pub fn all(x: f32) -> F4 {
            F4([x; 4])
        }
        #[inline(always)]
        pub fn to(self) -> [f32; 4] {
            self.0
        }
        #[inline(always)]
        pub fn add(self, b: F4) -> F4 {
            self.by(b, |a, b| a + b)
        }
        #[inline(always)]
        pub fn sub(self, b: F4) -> F4 {
            self.by(b, |a, b| a - b)
        }
        #[inline(always)]
        pub fn mul(self, b: F4) -> F4 {
            self.by(b, |a, b| a * b)
        }
        #[inline(always)]
        pub fn min(self, b: F4) -> F4 {
            self.by(b, |a, b| if a < b { a } else { b })
        }
        #[inline(always)]
        pub fn max(self, b: F4) -> F4 {
            self.by(b, |a, b| if a > b { a } else { b })
        }
        #[inline(always)]
        pub fn whole(self) -> ([i32; 4], F4) {
            let i = self.0.map(|x| x as i32);
            (i, F4(i.map(|x| x as f32)))
        }
    }
}

pub use of::F4;

impl F4 {
    /// From this to `b`, by `t`.
    #[inline(always)]
    pub fn mix(self, b: F4, t: F4) -> F4 {
        self.add(b.sub(self).mul(t))
    }
}
