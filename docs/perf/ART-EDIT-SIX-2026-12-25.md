# relay-art: where the seconds of a small edit go, 2026-12-25

Six recipes a stranger made (a typewriter, a wolf, a woman's face with long hair, a knight, a man walking, a woman in a dress), each built and drawn, then one colour
changed, one length, and the colour again, by a daemon that stays up under 6 GB with 4 threads. A Ryzen 7 9800X3D (8 cores, 16 threads), RTX 4070, release build
without LTO **and with overflow and debug checks on, before and after alike**: slower than what is installed. Before: `185f7ad86`. After: this one, but the wolf's,
drawn before rays went four boxes at a time. One run of each. **Other jobs share the processor (all together held to 12 threads) and the graphics card, and seconds swing by half
or more between runs, the knight's and the walk's here against us; the CPU seconds are what to compare.** "First picture" is what the answer says of the first of three pictures of a call (the walk is one).
The dress was measured before only.

| Picture, then | First picture before s | after s | Whole call before s | after s | Before CPU s | After CPU s | Before load | After load | Before peak GB | After peak GB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| typewriter: nothing kept | 37.0 | 31.0 | 42.7 | 36.5 | 112.1 | 102.7 | 23 | 21 | 1.58 | 1.96 |
| typewriter: **a colour** | 7.4 | 5.0 | 14.2 | 11.3 | 27.0 | 10.3 | 21 | 21 | 2.01 | 2.06 |
| typewriter: a length | 29.0 | 27.0 | 35.8 | 33.1 | 91.8 | 87.2 | 24 | 21 | 2.53 | 2.88 |
| typewriter: **another colour** | 11.0 | 1.6 | 17.5 | 10.0 | 23.8 | 8.6 | 26 | 21 | 2.65 | 2.53 |
| wolf: nothing kept | 57.0 | 33.0 | 84.8 | 55.2 | 178.0 | 107.1 | 26 | 11 | 1.95 | 1.96 |
| wolf: **a colour** | 29.0 | 15.0 | 57.3 | 37.4 | 79.7 | 43.4 | 24 | 10 | 1.82 | 1.88 |
| wolf: a length | 9.0 | 6.9 | 34.7 | 36.8 | 14.4 | 12.8 | 18 | 9 | 1.88 | 2.06 |
| wolf: **another colour** | 24.0 | 12.0 | 51.3 | 34.9 | 78.4 | 42.1 | 12 | 10 | 1.66 | 1.92 |
| face_w: nothing kept | 61.0 | 51.0 | 100.7 | 93.1 | 208.2 | 177.9 | 16 | 7 | 2.28 | 2.99 |
| face_w: **a colour** | 18.0 | 15.0 | 62.9 | 54.1 | 22.5 | 22.5 | 19 | 12 | 1.98 | 2.21 |
| face_w: a length | 131.0 | 51.0 | 239.7 | 88.1 | 225.8 | 179.7 | 12 | 10 | 2.08 | 2.50 |
| face_w: **another colour** | 33.0 | 14.0 | 85.9 | 57.3 | 25.5 | 20.0 | 18 | 16 | 1.56 | 1.94 |
| knight: nothing kept | 64.0 | 104.0 | 72.1 | 114.8 | 238.6 | 230.3 | 18 | 15 | 2.39 | 2.27 |
| knight: **a colour** | 6.1 | 8.8 | 17.0 | 23.7 | 11.8 | 12.7 | 19 | 10 | 2.37 | 2.05 |
| knight: a length | 60.0 | 98.0 | 67.8 | 110.9 | 223.2 | 219.4 | 17 | 22 | 2.30 | 1.99 |
| knight: **another colour** | 6.1 | 12.0 | 14.1 | 22.6 | 11.3 | 11.7 | 16 | 26 | 2.89 | 1.93 |
| walk: nothing kept | 142.0 | 195.0 | 142.5 | 195.6 | 247.0 | 236.2 | 21 | 29 | 1.77 | 1.49 |
| walk: **a colour** | 11.0 | 19.0 | 11.1 | 19.9 | 20.0 | 20.4 | 19 | 24 | 1.61 | 1.15 |
| walk: a length | 43.0 | 119.0 | 43.8 | 119.5 | 156.5 | 152.3 | 14 | 17 | 2.31 | 1.16 |
| walk: **another colour** | 7.1 | 15.0 | 7.5 | 16.0 | 16.5 | 20.0 | 13 | 21 | 2.30 | 1.07 |
| dress: nothing kept | 123.0 | - | 130.4 | - | 246.7 | - | 18 | - | 1.59 | - |
| dress: **a colour** | 1.4 | - | 10.8 | - | 11.9 | - | 17 | - | 1.91 | - |
| dress: a length | 97.0 | - | 104.8 | - | 252.6 | - | 15 | - | 1.76 | - |
| dress: **another colour** | 1.7 | - | 10.9 | - | 12.0 | - | 15 | - | 1.56 | - |

What was mended, by what a profile said:

| Step | Before | After | Why |
| --- | ---: | ---: | --- |
| typewriter, a colour: heights and relief of a 4096 px painting | 3.0 s | 0 | made again though only a colour changed; now kept, in 2 bytes a pixel |
| wolf, a colour: the coat painted | 17.7 s | 6.2 to 7.6 s | 44% of it looked for the lock on top among all locks within three of the largest's lengths; each box of space now has its own list |
| wolf, nothing kept: heights and colours | 36.7 s | 14.3 s | the same |
| face, a length: rays down to the detailed mesh, and round each place | 27.4 s (load 12) | 6.9 s (load 10) | half of all the processor's time was one ray walk that the compiler had taken apart into single numbers |
| hair up close at half size on the card, two close-ups, least of 7 drawings | 3.26 and 3.19 s | 2.31 and 2.38 s | each part of a strand lies in 3 to 6 small boxes, and a ray through the hair's density goes over empty cells at once |

The hair's gain at full size is smaller than the card's own swing: 11 to 14 s a close-up of the wolf before, 9.8 to 15 s after.

The nine pictures of the face, the knight and the wolf after all four edits, before against after: the same but for one step in 255 here and there; 0.5% of the wolf's whole picture differ, by 11 at most, 0.14% of one of the
knight's, by 23 at most, on single pixels.

What still takes longer than ten seconds: a face or a beast with hair drawn up close (15 to 22 s a picture, nearly all on the card); any change of shape (the cloth falls again, all is laid out, baked and
painted anew: 150 to 230 processor seconds).

Memory: the stop at 6 GB that a stranger met three times while a person was painted at 4096 px was **not met again here**, before or after: the peaks above, and the knight and then the face built in one
daemon with 6 threads, 1.87 and 2.19 GB at most. So it is not shown to be mended. What a daemon keeps of earlier figures now goes, oldest first and no more than is short, before a call starts (2.4 GB)
and before a painting (one and a half times what it is reckoned to take); until now it went only while another call was waiting.
