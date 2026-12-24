# Real measurements for 3D people and animals

Published measurements for modelling believable people and animals. 915 measured values and 27 estimates. The same numbers are in `measurements.csv`, one value per row.

## Read this first

- **Do not mix tables to show ageing.** Compare ages only inside one table. Different studies measured different populations with different tools, and the gap between two studies can be bigger than 40 years of ageing. Cheekbone width is the clearest case: 142 mm with calipers in the US, 118 mm between scan points in the Czech study.
- **Pick one table as the base of a head,** then fill gaps from the others. The Czech table is the best base for ageing. The US table is the best base for overall head, jaw and neck size.
- **These are averages of groups.** A real person is not average everywhere. Move each measure by up to one or two spreads (SD) to get different people.
- **None of the age studies followed the same people over time.** Part of an age difference can be a difference between generations.
- **Units stay as the source printed them,** so some tables are in mm, some in cm and a few in m. Read the unit column.
- **Estimates are marked ESTIMATE** in the table here, and the CSV `sample` cell starts with `ESTIMATE:`.
- **Blank mean in the CSV** means the source gives only a range or a maximum. It is in the `spread` column.

## 1. Faces

Ages asked for were about 25, 45 and 70. Each column shows the real age band of the study.

Some landmark words: the *nasion* is the dip at the top of the nose, the *glabella* is the bump between the brows, the *philtrum* is the groove from nose to lip.

### Main face table (Czech, 3D scans)

Czech adults, 3D surface scan. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC9759541>)

Best single source for ageing, because all three ages were measured the same way. Its face width is far smaller than the US caliper value because the scan point sits further forward; use the US value for true cheekbone width.

| part | measure | unit | women 20-40 (mean 27), n=69 | women 41-60 (mean 50), n=80 | women 61-83 (mean 70), n=51 | men 20-40 (mean 27), n=63 | men 41-60 (mean 51), n=64 | men 61-83 (mean 68), n=25 |
|---|---|---|---:|---:|---:|---:|---:|---:|
| eyes | eye opening width, right (inner corner to outer corner) | mm | 27.89 ± 1.88 | 26.89 ± 2.01 | 24.82 ± 2.14 | 29.14 ± 2.23 | 27.84 ± 2.18 | 25.66 ± 1.95 |
| eyes | eye opening height, right (lid edge to lid edge) | mm | 9.90 ± 1.34 | 9.55 ± 1.45 | 9.06 ± 1.43 | 9.76 ± 1.53 | 9.62 ± 1.38 | 9.30 ± 1.41 |
| eyes | distance between inner eye corners | mm | 32.33 ± 2.84 | 33.73 ± 3.21 | 37.03 ± 3.76 | 34.13 ± 2.64 | 36.21 ± 4.23 | 37.02 ± 3.97 |
| eyes | distance between outer eye corners | mm | 87.26 ± 3.64 | 86.97 ± 3.82 | 86.26 ± 3.19 | 91.47 ± 3.82 | 91.41 ± 3.89 | 88.15 ± 3.19 |
| nose | nose length along the bridge (nasion to tip) | mm | 44.90 ± 3.21 | 45.92 ± 3.43 | 44.82 ± 3.88 | 48.63 ± 3.72 | 49.22 ± 3.83 | 49.53 ± 2.81 |
| nose | nose height (nasion to base of nose) | mm | 49.48 ± 3.58 | 50.16 ± 2.93 | 51.93 ± 3.28 | 53.91 ± 3.80 | 54.43 ± 3.45 | 54.26 ± 2.56 |
| nose | nose width (nostril wing to nostril wing) | mm | 31.62 ± 2.59 | 33.03 ± 2.84 | 34.41 ± 2.62 | 34.72 ± 2.83 | 37.59 ± 2.86 | 37.38 ± 2.57 |
| nose | nose depth (tip to base of nose) | mm | 18.84 ± 1.92 | 19.98 ± 1.99 | 20.38 ± 2.34 | 19.99 ± 1.85 | 21.83 ± 2.29 | 23.16 ± 2.45 |
| mouth | mouth width (corner to corner) | mm | 48.09 ± 3.35 | 48.83 ± 3.70 | 50.63 ± 3.82 | 51.28 ± 3.81 | 53.79 ± 4.38 | 52.68 ± 4.31 |
| mouth | red lip height, both lips together | mm | 14.64 ± 2.40 | 12.28 ± 2.70 | 11.01 ± 2.24 | 14.68 ± 3.15 | 11.88 ± 2.66 | 9.17 ± 1.94 |
| mouth | philtrum height (base of nose to top of red lip) | mm | 15.14 ± 2.10 | 16.25 ± 2.09 | 16.61 ± 2.24 | 16.76 ± 2.67 | 18.28 ± 2.35 | 19.63 ± 3.27 |
| face | face height (nasion to front of chin) | mm | 100.83 ± 5.02 | 101.24 ± 6.00 | 100.89 ± 5.34 | 107.98 ± 6.14 | 109.67 ± 6.91 | 110.46 ± 5.74 |
| face | lower face height (base of nose to front of chin) | mm | 52.19 ± 4.42 | 51.82 ± 3.89 | 52.10 ± 3.71 | 55.89 ± 4.84 | 56.42 ± 5.60 | 56.75 ± 5.28 |
| face | face width between cheekbone points on the scan | mm | 109.44 ± 6.45 | 112.65 ± 6.47 | 114.14 ± 6.46 | 118.37 ± 5.14 | 120.66 ± 5.71 | 119.31 ± 5.10 |

### Face, head and neck by caliper and tape (US workers)

US respirator users, NIOSH survey, Table 11 unweighted totals. Spread: ± is SD. [Source](<https://nap.nationalacademies.org/resource/11815/Anthrotech_report.pdf>)

The oldest band stops at 66, so it has no age 70 value. Mixed ethnic groups, chosen to match the US workforce.

| part | measure | unit | women 18-29, n=307 | women 30-44, n=508 | women 45-66, n=639 | men 18-29, n=551 | men 30-44, n=1095 | men 45-66, n=897 |
|---|---|---|---:|---:|---:|---:|---:|---:|
| face | cheekbone width (bizygomatic, widest point) | mm | 135.04 ± 6.35 | 136.21 ± 6.82 | 136.85 ± 6.30 | 142.48 ± 7.35 | 143.41 ± 6.64 | 145.35 ± 6.54 |
| face | face height (sellion at the nose bridge to under the chin) | mm | 112.87 ± 6.24 | 114.17 ± 6.30 | 114.92 ± 6.63 | 120.90 ± 6.67 | 123.21 ± 6.95 | 124.57 ± 7.35 |
| jaw | jaw width (bigonial, corner to corner) | mm | 108.71 ± 7.89 | 111.57 ± 9.79 | 113.12 ± 9.14 | 118.93 ± 10.52 | 120.39 ± 10.67 | 122.17 ± 10.66 |
| forehead | narrowest forehead width | mm | 102.77 ± 5.36 | 103.31 ± 5.61 | 103.43 ± 5.54 | 104.38 ± 5.99 | 105.28 ± 5.66 | 106.91 ± 5.56 |
| eyes | distance between pupils | mm | 61.60 ± 3.70 | 62.97 ± 4.03 | 64.02 ± 3.83 | 63.78 ± 3.56 | 64.99 ± 3.77 | 65.97 ± 3.73 |
| nose | nose width (nostril wing to nostril wing) | mm | 33.10 ± 3.86 | 35.27 ± 4.81 | 37.55 ± 4.78 | 36.39 ± 4.07 | 37.26 ± 4.66 | 39.36 ± 4.98 |
| nose | nose height (sellion to base of nose) | mm | 47.30 ± 3.86 | 47.39 ± 3.78 | 48.10 ± 3.77 | 50.70 ± 3.92 | 51.82 ± 4.09 | 52.67 ± 4.11 |
| nose | nose root width | mm | 16.52 ± 1.91 | 16.58 ± 2.08 | 16.70 ± 2.06 | 16.73 ± 2.42 | 16.65 ± 2.19 | 16.72 ± 2.35 |
| mouth | mouth width (corner to corner) | mm | 46.68 ± 3.78 | 49.20 ± 4.33 | 50.31 ± 4.41 | 49.92 ± 4.03 | 51.53 ± 4.08 | 52.86 ± 4.25 |
| head | head width | mm | 146.77 ± 5.19 | 146.53 ± 5.71 | 147.45 ± 6.01 | 152.08 ± 5.97 | 152.82 ± 5.81 | 154.05 ± 6.00 |
| head | head length (front to back) | mm | 187.54 ± 7.65 | 187.52 ± 7.35 | 187.61 ± 7.77 | 196.26 ± 7.79 | 197.76 ± 7.37 | 197.54 ± 7.46 |
| head | head circumference | mm | 556.30 ± 19.02 | 558.80 ± 19.32 | 559.88 ± 22.30 | 572.81 ± 17.53 | 576.38 ± 17.56 | 577.72 ± 17.29 |
| neck | neck circumference | mm | 325.97 ± 24.54 | 347.53 ± 32.25 | 351.62 ± 32.34 | 394.92 ± 29.22 | 406.94 ± 32.69 | 412.93 ± 32.61 |

### Young against old, with angles and separate lips (Slovenia)

Slovenian adults, 3D scan; the paper also says 50 per group. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC7224454>)

No middle age group. The old men's forehead slope has a very wide spread (19.0), probably because a receded hairline moves the upper point.

| part | measure | unit | women mean 23.2, n=45 | women mean 77.9, n=49 | men mean 23.6, n=45 | men mean 75.3, n=41 |
|---|---|---|---:|---:|---:|---:|
| jaw | jaw width at the gonion points | mm | 116.5 ± 5.8 | 127.4 ± 8.4 | 124.3 ± 7.5 | 138.7 ± 9.9 |
| face | face height (nasion to under the chin) | mm | 111.3 ± 5.4 | 112.0 ± 6.9 | 119.3 ± 5.7 | 123.8 ± 6.4 |
| forehead | forehead slope (face vertical to the brow-to-hairline line; bigger = leans back more) | deg | 11.0 ± 4.6 | 14.4 ± 7.5 | 11.5 ± 5.8 | 24.7 ± 19.0 |
| forehead | brow ridge angle (nasion, glabella, hairline; smaller = heavier brow ridge) | deg | 159.5 ± 5.1 | 162.0 ± 7.7 | 156.5 ± 7.2 | 152.4 ± 6.3 |
| mouth | upper red lip height | mm | 8.2 ± 1.1 | 5.2 ± 1.6 | 8.9 ± 1.8 | 5.3 ± 1.8 |
| mouth | lower red lip height | mm | 9.5 ± 1.7 | 6.2 ± 1.9 | 9.1 ± 1.8 | 6.4 ± 2.3 |
| mouth | upper lip height (base of nose to lip parting) | mm | 19.8 ± 2.4 | 20.1 ± 2.9 | 21.7 ± 2.4 | 22.9 ± 2.8 |
| mouth | mouth width (corner to corner) | mm | 45.4 ± 3.9 | 44.3 ± 5.7 | 47.2 ± 3.2 | 47.8 ± 5.5 |
| nose | nose width (nostril wing to nostril wing) | mm | 31.8 ± 2.2 | 35.3 ± 2.2 | 34.8 ± 2.3 | 39.2 ± 3.9 |
| nose | nose to lip angle (nasolabial) | deg | 114.2 ± 10.3 | 110.1 ± 13.9 | 112.5 ± 11.2 | 111.6 ± 14.5 |
| eyes | distance between inner eye corners | mm | 34.4 ± 3.4 | 37.1 ± 3.7 | 34.9 ± 3.2 | 39.5 ± 3.3 |

### Women only: eyelid, brow, lips, philtrum, angles, cheek volume (Korea)

Korean women, 3D photograph. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC7875215>)

| part | measure | unit | women 20-39 (mean 26), n=48 | women 40-59 (mean 51), n=56 | women 60-79 (mean 69), n=88 |
|---|---|---|---:|---:|---:|
| eyes | eye opening width (inner corner to outer corner), mean of both eyes | mm | 26.26 ± 1.58 | 25.56 ± 1.48 | 23.46 ± 1.67 |
| eyes | eye opening height, mean of both eyes | mm | 9.16 ± 1.18 | 8.00 ± 1.31 | 6.61 ± 1.24 |
| eyes | upward slant of the eye opening | deg | 8.03 ± 2.56 | 7.42 ± 2.54 | 6.59 ± 6.32 |
| brow | brow height (upper lid edge to brow) | mm | 13.42 ± 2.33 | 14.07 ± 2.54 | 15.42 ± 2.82 |
| face | upper face height (hairline to glabella) | mm | 53.64 ± 4.92 | 51.48 ± 5.28 | 51.19 ± 5.68 |
| face | middle face height (glabella to base of nose) | mm | 70.81 ± 3.55 | 70.68 ± 3.67 | 71.43 ± 4.12 |
| face | lower face height (base of nose to under the chin) | mm | 62.60 ± 4.27 | 65.39 ± 3.58 | 65.72 ± 4.05 |
| mouth | philtrum height (base of nose to top of red lip) | mm | 12.94 ± 2.09 | 15.15 ± 1.61 | 15.47 ± 2.04 |
| mouth | philtrum width (ridge to ridge) | mm | 12.73 ± 1.42 | 12.63 ± 1.21 | 13.36 ± 1.54 |
| mouth | upper red lip height | mm | 6.91 ± 1.26 | 6.94 ± 1.19 | 7.03 ± 1.26 |
| mouth | lower red lip height | mm | 9.58 ± 1.41 | 9.11 ± 1.55 | 8.32 ± 1.68 |
| nose | nose bridge angle (nasofrontal: glabella, nasion, tip) | deg | 145.61 ± 5.02 | 146.55 ± 4.78 | 148.07 ± 4.88 |
| nose | nose projection angle (nasofacial) | deg | 29.12 ± 2.95 | 28.42 ± 2.96 | 27.77 ± 2.87 |
| nose | angle at the nose tip in profile (nasion, tip, chin) | deg | 135.04 ± 4.54 | 136.65 ± 4.87 | 137.47 ± 4.50 |
| nose | nose to lip angle (nasolabial) | deg | 108.32 ± 8.79 | 109.18 ± 7.98 | 108.32 ± 8.39 |
| chin | lip to chin fold angle (labiomental) | deg | 143.58 ± 10.48 | 144.65 ± 9.84 | 147.18 ± 8.74 |
| cheeks | middle face volume (cheek region, both sides) | ml | 569.94 ± 66.98 | 558.66 ± 49.86 | 572.04 ± 59.08 |

### Women only: lip shape with age (China)

Chinese women, 3D scan. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC7984336>)

| part | measure | unit | women 20s (mean 24.6), n=48 | women 40s (mean 45.0), n=43 | women 50s (mean 56.0), n=35 |
|---|---|---|---:|---:|---:|
| mouth | philtrum width (ridge to ridge) | mm | 11.71 ± 1.35 | 11.22 ± 1.70 | 12.02 ± 2.14 |
| mouth | upper red lip height | mm | 8.10 ± 1.40 | 7.43 ± 1.35 | 6.57 ± 1.38 |
| mouth | lower red lip height | mm | 9.79 ± 1.56 | 9.00 ± 1.69 | 8.57 ± 1.62 |
| mouth | skin height of the upper lip (nose to red lip) | mm | 13.75 ± 1.82 | 15.37 ± 1.99 | 16.74 ± 1.66 |
| mouth | mouth width (corner to corner) | mm | 45.38 ± 2.93 | 49.15 ± 3.42 | 49.51 ± 2.89 |

### Chin, nose and lips in a large group (US, European ancestry)

US adults of European ancestry, 3D scan; age given only as 20 or older. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC9529307>)

| part | measure | unit | women 20 and over, n=1028 | men 20 and over, n=545 |
|---|---|---|---:|---:|
| chin | chin height (bottom of red lower lip to under the chin) | mm | 39.3 ± 3.7 | 43.7 ± 3.9 |
| nose | nose length along the bridge (nasion to tip) | mm | 47.5 ± 3.6 | 49.4 ± 3.8 |
| nose | nose height (nasion to base of nose) | mm | 54.8 ± 3.8 | 56.6 ± 3.8 |
| nose | nose width at the base of the wings | mm | 33.1 ± 2.3 | 35.8 ± 2.6 |
| nose | nose depth (tip to base of nose) | mm | 20.2 ± 1.9 | 21.0 ± 2.0 |
| mouth | philtrum height (base of nose to top of red lip) | mm | 14.3 ± 2.4 | 16.5 ± 2.7 |
| mouth | red lip height, both lips together | mm | 14.3 ± 2.8 | 14.3 ± 3.3 |

### Chin width on bone (Israel, CT)

Adults of European origin, head CT, Haifa. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC7345472>)

These are bone sizes. The skin adds width, and no skin-surface chin width with an age split was found.

| part | measure | unit | women 18-96 (mean 55), n=216 | men 18-96 (mean 51), n=203 |
|---|---|---|---:|---:|
| chin | chin width on bone (left bump to right bump of the chin, mental tubercles) | mm | 23.18 ± 5.71 | 28.18 ± 5.62 |
| chin | chin height on bone | mm | 21.02 ± 2.58 | 21.58 ± 3.10 |

### Chin and philtrum in young adults (Spain)

Spanish adults with normal bite, 3D photograph. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC6714104>)

| part | measure | unit | women 20-30 (mean 22.9), n=50 | men 20-30 (mean 22.4), n=50 |
|---|---|---|---:|---:|
| chin | chin height (bottom of red lower lip to under the chin) | mm | 38.14 ± 3.68 | 39.07 ± 7.01 |
| chin | chin tip height (front of chin to under the chin) | mm | 12.08 ± 2.98 | 12.91 ± 3.22 |
| mouth | philtrum width (ridge to ridge) | mm | 9.29 ± 1.95 | 10.62 ± 2.43 |
| face | distance between the ear notches (tragus to tragus) | mm | 128.22 ± 6.37 | 134.97 ± 5.44 |

### Jaw corner angle (Turkey, cone beam CT)

Turkish patients, right side. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC9191628>)

| part | measure | unit | women 20-39, n=28 | women 40-59, n=53 | women 60-77, n=18 | men 20-39, n=22 | men 40-59, n=46 | men 60-77, n=20 |
|---|---|---|---:|---:|---:|---:|---:|---:|
| jaw | jaw corner angle (gonial angle; bigger = more open and sloping jaw) | deg | 125.83 ± 7.87 | 124.82 ± 5.83 | 124.81 ± 5.91 | 120.27 ± 6.15 | 120.66 ± 6.22 | 122.18 ± 7.16 |

### Forehead slope by decade (Korea)

Korean adults, 100 men and 100 women in total, number per decade not reported. Spread: brackets are the 95% confidence interval of the mean. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC4876163>)

The source gives a 95% confidence interval of the mean, not a spread between people. No age 70 group.

| part | measure | unit | women 20s | women 40s | women 50s | men 20s | men 40s | men 50s |
|---|---|---|---:|---:|---:|---:|---:|---:|
| forehead | forehead slope against vertical (glabella to hairline; negative = leans back) | deg | -11.02 (-12.95 to -9.22) | -13.00 (-14.50 to -11.51) | -14.38 (-15.87 to -12.72) | -13.01 (-14.98 to -11.12) | -18.50 (-20.02 to -16.82) | -17.00 (-18.63 to -15.41) |

### Brow height, women and men at three ages (Nigeria)

Nigerian adults, both eyes measured. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC5586704>)

| part | measure | unit | women 21-40, n=65 | women 41-60, n=68 | women 61-80, n=66 | men 21-40, n=62 | men 41-60, n=72 | men 61-80, n=64 |
|---|---|---|---:|---:|---:|---:|---:|---:|
| brow | brow height (upper lash line to lower edge of the brow at its peak) | mm | 13.7 ± 2.8 | 13.4 ± 2.6 | 13.5 ± 3.6 | 13.1 ± 2.2 | 12.8 ± 2.2 | 13.2 ± 3.2 |
| eyes | eye opening height at the pupil | mm | 10.7 ± 1.1 | 10.5 ± 1.5 | 10.1 ± 1.4 | 10.6 ± 1.0 | 10.7 ± 1.5 | 10.3 ± 1.4 |

### Nose tip and nose angles in young adults (Hong Kong)

Hong Kong Chinese adults. Spread: ± is SD. [Source](<https://repository.hku.hk/bitstream/10722/196268/1/Content.pdf>)

Only young adults. No study with a true tip angle by age was found; the Korean women's table has a different profile angle at the tip by age.

| part | measure | unit | women 18-35 (mean 23.6), n=52 | men 18-35 (mean 24.2), n=51 |
|---|---|---|---:|---:|
| nose | nose tip angle (bridge line to the line under the nose) | deg | 92.22 ± 7.81 | 88.65 ± 6.96 |
| nose | nose to lip angle (nasolabial) | deg | 105.60 ± 9.66 | 102.14 ± 9.82 |
| nose | nose bridge angle (nasofrontal) | deg | 143.51 ± 5.06 | 141.01 ± 4.77 |
| nose | angle between the nostril wings seen from below (al-prn-al) | deg | 102.30 ± 7.45 | 103.93 ± 6.89 |

### Cheek padding over bone, men by age (Nigeria, CT)

Nigerian men, head CT; number is for the cheek point above the second molar. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC12170741>)

Small groups, men only.

| part | measure | unit | men 18-32, n=17 | men 48-62, n=18 | men 63-100, n=8 |
|---|---|---|---:|---:|---:|
| cheeks | skin to bone thickness, cheek above the upper second molar | mm | 21.24 ± 5.85 | 20.61 ± 7.25 | 15.30 ± 2.12 |
| cheeks | skin to bone thickness, middle of the chewing muscle | mm | 22.49 ± 7.88 | 20.88 ± 6.14 | 18.39 ± 5.33 |
| cheeks | skin to bone thickness, cheekbone side | mm | 6.27 ± 2.48 | 6.14 ± 2.35 | 5.63 ± 1.68 |

### Cheek padding over the cheekbone, women and men by age (Greece, CT)

Greek adults, CT, left side. Spread: ± is SD. [Source](<https://www.springermedizin.de/facial-soft-tissue-depth-of-a-contemporary-adult-greek-populatio/27454606>)

Very small groups below age 65.

| part | measure | unit | women 18-34, n=8 | women 45-54, n=6 | women 65 and over, n=24 | men 18-34, n=8 | men 45-54, n=8 | men 65 and over, n=21 |
|---|---|---|---:|---:|---:|---:|---:|---:|
| cheeks | skin to bone thickness, cheekbone side (zygion) | mm | 7.86 ± 0.98 | 9.15 ± 0.99 | 9.17 ± 1.45 | 7.55 ± 0.13 | 8.61 ± 0.51 | 7.14 ± 1.29 |

### Neck length (US Army survey, model values)

ANSUR II, 1986 women and 4082 men; model value at median stature and BMI 25. Spread: brackets are a 95% prediction interval. [Source](<https://research.chalmers.se/publication/552208/file/552208_Fulltext.pdf>)

The interval is a 95% prediction interval. These are values from a statistical model fitted to measured people, not raw averages.

| part | measure | unit | women adult | men adult |
|---|---|---|---:|---:|
| neck | neck length (neck link of a body model) | cm | 10.8 (8.5 to 12.8) | 11.2 (9.1 to 13.5) |

### Neck width worked out from circumference

**ESTIMATE, not measured.** Worked out from: neck circumference from the US workers table divided by 3.1416, which assumes a round neck. [Source of the base numbers](<https://nap.nationalacademies.org/resource/11815/Anthrotech_report.pdf>)

No measured neck width or depth with sex and age was found. Real necks are not perfectly round, so treat this as a middle value between width and depth.

| part | measure | unit | women 18-29 | women 30-44 | women 45-66 | men 18-29 | men 30-44 | men 45-66 |
|---|---|---|---:|---:|---:|---:|---:|---:|
| neck | neck width | mm | 103.8 | 110.6 | 111.9 | 125.7 | 129.5 | 131.4 |

## 2. Ears

The *tragus* is the small flap in front of the ear hole. The *antihelix* is the inner ridge, the *helix* is the outer rim.

### Ear size by age (Switzerland, CT)

Swiss patients, CT, right ear. Spread: ± is SD. [Source](<https://www.wjgnet.com/1949-8470/full/v16/i12/760.htm>)

| part | measure | unit | women 18-30, n=18 | women 31-50, n=85 | women 51-70, n=101 | women 71-90, n=122 | men 18-30, n=35 | men 31-50, n=63 | men 51-70, n=140 | men 71-90, n=83 |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| ear | ear height (top to bottom) | cm | 6.03 ± 0.34 | 6.15 ± 0.43 | 6.43 ± 0.43 | 6.66 ± 0.44 | 6.44 ± 0.34 | 6.66 ± 0.48 | 6.97 ± 0.46 | 7.17 ± 0.43 |
| ear | ear width (tragus notch to back edge) | cm | 3.12 ± 0.20 | 3.14 ± 0.26 | 3.28 ± 0.25 | 3.44 ± 0.29 | 3.34 ± 0.27 | 3.40 ± 0.26 | 3.51 ± 0.32 | 3.66 ± 0.35 |
| ear | lower ear height (tragus notch to bottom of lobe) | cm | 2.43 ± 0.20 | 2.53 ± 0.26 | 2.67 ± 0.27 | 2.84 ± 0.32 | 2.51 ± 0.23 | 2.73 ± 0.34 | 2.84 ± 0.32 | 3.00 ± 0.31 |

### Parts of the ear in young adults (Turkey)

Turkish adults, digital caliper, right ear. Spread: ± is SD. [Source](<https://link.springer.com/doi/10.1007/s00266-005-6095-1>)

| part | measure | unit | women 18-25, n=150 | men 18-25, n=191 |
|---|---|---|---:|---:|
| ear | ear height (top to bottom) | mm | 59.5 ± 3.1 | 62.9 ± 3.5 |
| ear | ear width | mm | 31.2 ± 2.2 | 33.1 ± 2.1 |
| ear lobe | lobe height | mm | 17.9 ± 1.5 | 18.4 ± 1.7 |
| ear lobe | lobe width | mm | 18.9 ± 2.0 | 19.8 ± 1.9 |
| ear bowl | tragus to antihelix distance (width of the inner bowl) | mm | 16.5 ± 1.8 | 17.2 ± 1.8 |
| ear rim | tragus to outer rim distance (tragus to helix) | mm | 25.2 ± 1.9 | 26.6 ± 1.9 |
| ear | how far the ear sticks out (rim to side of head) | mm | 17.0 ± 1.9 | 17.6 ± 2.1 |

### Ear angle from the head and tilt (Canada, Farkas)

White Canadians, transparent protractor. Spread: ± is SD. [Source](<https://rd.springer.com/content/pdf/10.1007/978-1-4613-9999-5_2.pdf>)

The source treats an angle over 40 degrees as sticking out.

| part | measure | unit | women 18-19, n=51 | men 18-19, n=52 |
|---|---|---|---:|---:|
| ear | angle between ear and head, right ear | deg | 23.2 ± 7.8 | 22.9 ± 5.4 |
| ear | angle between ear and head, left ear | deg | 22.3 ± 6.6 | 23.0 ± 5.5 |
| ear | backward tilt of the ear from vertical, left ear | deg | 18.4 ± 4.8 | 20.0 ± 5.0 |

### Ear projection, lobe and canal opening by age (India)

North Indian adults, sexes not separated, at least 300 per group. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC11743906>)

| part | measure | unit | both 18-50 | both over 50 |
|---|---|---|---:|---:|
| ear | how far the ear sticks out (rim to side of head) | mm | 17.67 ± 2.85 | 20.29 ± 2.84 |
| ear lobe | lobe height (intertragic notch to bottom) | mm | 17.45 ± 2.63 | 19.38 ± 2.05 |
| ear canal | canal opening height | mm | 9.64 ± 1.07 | 9.22 ± 1.41 |
| ear canal | canal opening width | mm | 7.04 ± 0.94 | 7.07 ± 1.20 |

### How far each level of the ear sticks out (Indonesia)

Javanese adults, right ear. Spread: ± is SD. [Source](<https://repository.unair.ac.id/124808/1/13%20artikel.pdf>)

| part | measure | unit | women 17-35, n=428 | men 17-35, n=96 |
|---|---|---|---:|---:|
| ear | rim to head distance at the top | mm | 8.3 ± 2.4 | 11.9 ± 3.4 |
| ear | rim to head distance at the middle | mm | 15.4 ± 3.3 | 19.6 ± 4.2 |
| ear | rim to head distance at the bottom | mm | 11.9 ± 3.2 | 14.7 ± 4.9 |

## 3. Hands and feet

Bone lengths run joint to joint. Finger and toe lengths include the soft tip, so they do not add up exactly from the bones.

### Length of every finger bone (Turkey, X-ray)

Turkish adults, hand X-ray, joint to joint. Spread: ± is SD. [Source](<https://dergipark.org.tr/en/download/article-file/371684>)

Left out on purpose: the men's ring finger row repeats the women's numbers and the women's little finger tip bone repeats the ring finger, so both look like printing errors in the source. Estimates for those cells are in the next table.

| part | measure | unit | women mean 49.6, n=43 | men mean 40.5, n=22 |
|---|---|---|---:|---:|
| thumb | tip bone length (distal phalanx) | mm | 18.9 ± 1.7 | 20.5 ± 2.2 |
| thumb | base finger bone length (proximal phalanx) | mm | 27.4 ± 1.9 | 29.0 ± 2.3 |
| thumb | palm bone length (metacarpal) | mm | 42.0 ± 3.0 | 43.9 ± 4.7 |
| index finger | tip bone length (distal phalanx) | mm | 15.4 ± 1.7 | 15.8 ± 1.6 |
| index finger | middle bone length (middle phalanx) | mm | 21.0 ± 1.7 | 22.1 ± 2.5 |
| index finger | base finger bone length (proximal phalanx) | mm | 36.5 ± 2.4 | 37.9 ± 3.6 |
| index finger | palm bone length (metacarpal) | mm | 62.8 ± 4.0 | 65.2 ± 7.0 |
| middle finger | tip bone length (distal phalanx) | mm | 16.4 ± 1.6 | 17.0 ± 1.9 |
| middle finger | middle bone length (middle phalanx) | mm | 25.8 ± 2.0 | 26.8 ± 3.0 |
| middle finger | base finger bone length (proximal phalanx) | mm | 40.5 ± 2.7 | 42.6 ± 4.0 |
| middle finger | palm bone length (metacarpal) | mm | 60.5 ± 3.5 | 62.3 ± 6.3 |
| ring finger | tip bone length (distal phalanx) | mm | 16.8 ± 1.4 | see note |
| ring finger | middle bone length (middle phalanx) | mm | 24.5 ± 1.7 | see note |
| ring finger | base finger bone length (proximal phalanx) | mm | 37.8 ± 2.4 | see note |
| ring finger | palm bone length (metacarpal) | mm | 53.6 ± 3.5 | see note |
| little finger | tip bone length (distal phalanx) | mm | see note | 14.9 ± 1.6 |
| little finger | middle bone length (middle phalanx) | mm | 16.7 ± 2.0 | 17.23 ± 2.4 |
| little finger | base finger bone length (proximal phalanx) | mm | 29.7 ± 2.2 | 30.9 ± 3.1 |
| little finger | palm bone length (metacarpal) | mm | 50.0 ± 3.4 | 51.8 ± 5.6 |

### Estimates for the misprinted finger bones

**ESTIMATE, not measured.** Worked out from: the other sex's value for the same bone, scaled by the ratio between men and women for the middle finger bone in the same table. [Source of the base numbers](<https://dergipark.org.tr/en/download/article-file/371684>)

| part | measure | unit | women mean 49.6 | men mean 40.5 |
|---|---|---|---:|---:|
| ring finger | tip bone length (distal phalanx) | mm | see note | 17.4 |
| ring finger | middle bone length (middle phalanx) | mm | see note | 25.5 |
| ring finger | base finger bone length (proximal phalanx) | mm | see note | 39.8 |
| ring finger | palm bone length (metacarpal) | mm | see note | 55.2 |
| little finger | tip bone length (distal phalanx) | mm | 14.4 | see note |

### Nails, last joint width and hand size (Korea)

Korean adults, 30 per sex per decade. Spread: ± is SD. [Source](<https://koreascience.kr/article/JAKO201505555993948.pdf>)

| part | measure | unit | women 20-69 (mean 44.7), n=150 | men 20-69 (mean 44.8), n=150 |
|---|---|---|---:|---:|
| thumb | nail width | mm | 13.2 ± 1.1 | 15.2 ± 1.0 |
| thumb | nail length | mm | 14.6 ± 1.1 | 14.7 ± 1.0 |
| thumb | nail side-to-side curve radius (smaller = more curved) | mm | 9.6 ± 0.8 | 11.4 ± 1.3 |
| thumb | finger width at the last joint | mm | 18.8 ± 1.7 | 22.3 ± 1.9 |
| index finger | nail width | mm | 11.1 ± 1.1 | 12.3 ± 1.0 |
| index finger | nail length | mm | 12.1 ± 1.1 | 13.0 ± 1.0 |
| index finger | nail side-to-side curve radius (smaller = more curved) | mm | 7.4 ± 0.7 | 8.9 ± 1.2 |
| index finger | finger width at the last joint | mm | 15.4 ± 1.4 | 18.8 ± 2.1 |
| middle finger | nail width | mm | 11.5 ± 1.1 | 12.6 ± 1.0 |
| middle finger | nail length | mm | 12.6 ± 1.0 | 13.4 ± 1.0 |
| middle finger | nail side-to-side curve radius (smaller = more curved) | mm | 7.3 ± 1.0 | 8.8 ± 1.2 |
| middle finger | finger width at the last joint | mm | 15.1 ± 1.4 | 18.6 ± 2.0 |
| ring finger | nail width | mm | 10.7 ± 0.9 | 11.7 ± 1.1 |
| ring finger | nail length | mm | 11.8 ± 0.9 | 12.4 ± 1.1 |
| ring finger | nail side-to-side curve radius (smaller = more curved) | mm | 6.8 ± 0.8 | 7.3 ± 1.0 |
| ring finger | finger width at the last joint | mm | 14.4 ± 1.2 | 17.3 ± 1.8 |
| little finger | nail width | mm | 8.8 ± 0.8 | 9.8 ± 1.0 |
| little finger | nail length | mm | 9.8 ± 0.8 | 10.5 ± 0.9 |
| little finger | nail side-to-side curve radius (smaller = more curved) | mm | 5.2 ± 0.7 | 5.8 ± 0.9 |
| little finger | finger width at the last joint | mm | 12.0 ± 1.3 | 15.4 ± 1.3 |
| hand | hand length, right | mm | 174.8 ± 7.7 | 186.7 ± 8.3 |
| hand | hand width, right | mm | 74.9 ± 4.8 | 81.5 ± 5.5 |

### Thumb and index finger in a large group (US Army 1988)

US Army hand survey. Spread: ± is SD. [Source](<https://apps.dtic.mil/sti/pdfs/ADA244533.pdf>)

| part | measure | unit | women adult soldiers, n=1304 | men adult soldiers, n=1003 |
|---|---|---|---:|---:|
| thumb | thumb length (crease at the base to tip) | cm | 6.35 ± 0.48 | 6.97 ± 0.48 |
| thumb | thumb width at the joint | cm | 2.06 ± 0.13 | 2.40 ± 0.13 |
| index finger | index finger length (crease at the base to tip) | cm | 6.96 ± 0.46 | 7.53 ± 0.49 |

### Middle finger length and joint widths (US Army 1988)

US Army hand survey. Spread: ± is SD. [Source](<https://www.ece.uvic.ca/~bctill/papers/mocap/Greiner_1992.pdf>)

| part | measure | unit | women adult soldiers, n=1304 | men adult soldiers, n=1003 |
|---|---|---|---:|---:|
| middle finger | middle finger length (crease at the base to tip) | cm | 7.72 ± 0.51 | 8.38 ± 0.54 |
| middle finger | middle finger width at the middle joint | cm | 1.93 ± 0.13 | 2.25 ± 0.16 |
| index finger | index finger width at the last joint | cm | 1.73 ± 0.12 | 2.01 ± 0.15 |
| middle finger | middle finger circumference at the middle joint | cm | 6.13 ± 0.19 | 6.96 ± 0.20 |

### All five finger lengths (Turkey)

Turkish young adults, right hand, photograph. Spread: ± is SD. [Source](<https://synapse.koreamed.org/articles/1516087497>)

| part | measure | unit | women 18-30, n=32 | men 18-30, n=19 |
|---|---|---|---:|---:|
| thumb | finger length on the palm side (base crease to tip) | mm | 46.7 ± 4.6 | 50.6 ± 5.9 |
| index finger | finger length on the palm side (base crease to tip) | mm | 61.4 ± 3.1 | 66.5 ± 2.8 |
| middle finger | finger length on the palm side (base crease to tip) | mm | 67.9 ± 3.4 | 75.3 ± 3.7 |
| ring finger | finger length on the palm side (base crease to tip) | mm | 63.0 ± 3.3 | 70.6 ± 3.1 |
| little finger | finger length on the palm side (base crease to tip) | mm | 51.4 ± 2.8 | 58.5 ± 2.6 |

### Same finger, back of the hand against palm side (India)

Indian students, right-handed, hand on table. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC6688535>)

The same finger is about 3 cm longer on the back, because the knuckle sits well behind the web of skin.

| part | measure | unit | women 18-24, n=110 | men 18-24, n=90 |
|---|---|---|---:|---:|
| index finger | finger length on the back of the hand (knuckle to tip) | mm | 92.03 ± 4.50 | 100.26 ± 5.06 |
| index finger | finger length on the palm side (base crease to tip) | mm | 66.10 ± 3.92 | 70.80 ± 4.46 |
| ring finger | finger length on the back of the hand (knuckle to tip) | mm | 98.26 ± 5.11 | 107.46 ± 5.34 |
| ring finger | finger length on the palm side (base crease to tip) | mm | 68.34 ± 4.09 | 74.45 ± 4.56 |

### Finger thickness, women (India)

Indian women workers. Spread: ± is SD. [Source](<https://www.ece.uvic.ca/~bctill/papers/mocap/Nag_etal_2003.pdf>)

| part | measure | unit | women 16-58 (mean 32.3), n=95 |
|---|---|---|---:|
| thumb | finger width at the joint | cm | 1.47 ± 0.21 |
| thumb | finger depth at the joint (back to palm) | cm | 1.15 ± 0.16 |
| index finger | finger width at the middle joint | cm | 1.30 ± 0.17 |
| index finger | finger depth at the middle joint (back to palm) | cm | 1.13 ± 0.15 |
| index finger | finger width at the last joint | cm | 1.04 ± 0.16 |
| middle finger | finger width at the middle joint | cm | 1.33 ± 0.15 |
| middle finger | finger depth at the middle joint (back to palm) | cm | 1.19 ± 0.13 |
| middle finger | finger width at the last joint | cm | 1.04 ± 0.15 |
| middle finger | finger depth at the last joint (back to palm) | cm | 0.79 ± 0.13 |
| hand | hand thickness at the palm bones | cm | 2.22 ± 0.24 |
| hand | thumb pad thickness (thenar) | cm | 3.42 ± 0.52 |
| fist | fist circumference | cm | 23.51 ± 1.23 |

### Palm size (Colombia)

Colombian workers; the middle value is the median, not a mean. Spread: brackets are the 5th to 95th percentile. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC10308009/table/T1>)

| part | measure | unit | women 20-59, n=785 | men 20-59, n=1315 |
|---|---|---|---:|---:|
| palm | palm length (median) | cm | 9.23 (8.48 to 10.08) | 10.28 (9.28 to 11.23) |
| palm | palm width without thumb (median) | cm | 7.45 (6.85 to 8.03) | 8.45 (7.78 to 9.08) |

### How far each finger joint bends (review)

average across seven published studies, healthy adults. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC4372184/table/tbl3>)

0 is a straight finger. A full fist uses most of this range.

| part | measure | unit | both adult |
|---|---|---|---:|
| thumb | bend at the base knuckle (MCP) | deg | 61 ± 14 |
| thumb | bend at the thumb joint (IP) | deg | 81 ± 1 |
| index finger | bend at the base knuckle (MCP) | deg | 80 ± 13 |
| index finger | bend at the middle joint (PIP) | deg | 104 ± 5 |
| index finger | bend at the last joint (DIP) | deg | 68 ± 11 |
| middle finger | bend at the base knuckle (MCP) | deg | 85 ± 15 |
| middle finger | bend at the middle joint (PIP) | deg | 107 ± 6 |
| middle finger | bend at the last joint (DIP) | deg | 70 ± 12 |
| ring finger | bend at the base knuckle (MCP) | deg | 87 ± 16 |
| ring finger | bend at the middle joint (PIP) | deg | 107 ± 3 |
| ring finger | bend at the last joint (DIP) | deg | 66 ± 9 |
| little finger | bend at the base knuckle (MCP) | deg | 86 ± 17 |
| little finger | bend at the middle joint (PIP) | deg | 104 ± 6 |
| little finger | bend at the last joint (DIP) | deg | 69 ± 10 |

### Fist volume

adults, water displacement. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC4976119/table/tab02>)

| part | measure | unit | women adult (mean 32.7 for all), n=47 | men adult (mean 32.7 for all), n=20 |
|---|---|---|---:|---:|
| fist | fist volume | ml | 217.9 ± 27.1 | 321.1 ± 43.0 |

### Skin stretch over a bent middle joint (Hong Kong)

healthy adults, 15 women and 15 men; average of all fingers. Spread: no spread in source. [Source](<https://repository.hku.hk/bitstream/10722/347144/1/content.docx>)

The text gives no spread for this number.

| part | measure | unit | both 20-31, n=30 |
|---|---|---|---:|
| finger skin | skin stretch over the middle joint when the finger bends fully | % | 45.0 |

### Length of every toe bone (India, X-ray)

Indian adults, X-ray of both feet. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC5713710>)

| part | measure | unit | women 21-37 (mean 28.0), n=27 | men 21-36 (mean 27.8), n=33 |
|---|---|---|---:|---:|
| big toe | foot bone length behind the toe (metatarsal) | mm | 50.09 ± 3.06 | 56.42 ± 4.41 |
| big toe | base toe bone length (proximal phalanx) | mm | 25.8 ± 2.21 | 28.0 ± 2.40 |
| big toe | tip toe bone length (distal phalanx) | mm | 20.8 ± 1.90 | 22.5 ± 1.85 |
| second toe | foot bone length behind the toe (metatarsal) | mm | 62.46 ± 3.45 | 67.61 ± 3.49 |
| second toe | base toe bone length (proximal phalanx) | mm | 24.2 ± 1.62 | 26.3 ± 2.08 |
| second toe | middle toe bone length (middle phalanx) | mm | 9.3 ± 2.06 | 11.1 ± 1.81 |
| second toe | tip toe bone length (distal phalanx) | mm | 6.9 ± 1.32 | 6.9 ± 1.41 |
| third toe | foot bone length behind the toe (metatarsal) | mm | 60.92 ± 2.99 | 65.88 ± 4.41 |
| third toe | base toe bone length (proximal phalanx) | mm | 22.6 ± 1.51 | 24.6 ± 1.77 |
| third toe | middle toe bone length (middle phalanx) | mm | 7.4 ± 2.17 | 9.7 ± 2.07 |
| third toe | tip toe bone length (distal phalanx) | mm | 6.3 ± 1.25 | 6.3 ± 1.51 |
| fourth toe | foot bone length behind the toe (metatarsal) | mm | 60.78 ± 2.91 | 66.52 ± 3.98 |
| fourth toe | base toe bone length (proximal phalanx) | mm | 20.9 ± 1.44 | 22.8 ± 1.67 |
| fourth toe | middle toe bone length (middle phalanx) | mm | 5.8 ± 1.44 | 7.6 ± 1.92 |
| fourth toe | tip toe bone length (distal phalanx) | mm | 5.3 ± 1.23 | 5.6 ± 1.44 |
| little toe | foot bone length behind the toe (metatarsal) | mm | 58.34 ± 2.90 | 64.32 ± 3.57 |
| little toe | base toe bone length (proximal phalanx) | mm | 19.3 ± 1.31 | 21.3 ± 1.54 |
| little toe | middle toe bone length (middle phalanx) | mm | 5.1 ± 0.81 | 5.8 ± 0.97 |
| little toe | tip toe bone length (distal phalanx) | mm | 4.4 ± 1.03 | 5.2 ± 1.33 |

### Heel to each toe tip, ball and heel width (India)

Rajasthan adults, right foot. Spread: ± is SD. [Source](<https://dergipark.org.tr/en/download/article-file/4371864>)

| part | measure | unit | women 17-26, n=77 | men 17-26, n=128 |
|---|---|---|---:|---:|
| big toe | heel to toe tip length | cm | 21.30 ± 1.35 | 23.13 ± 1.03 |
| second toe | heel to toe tip length | cm | 20.85 ± 1.45 | 22.74 ± 1.10 |
| third toe | heel to toe tip length | cm | 20.18 ± 1.48 | 21.93 ± 1.13 |
| fourth toe | heel to toe tip length | cm | 19.02 ± 1.47 | 20.60 ± 1.15 |
| little toe | heel to toe tip length | cm | 17.53 ± 1.40 | 18.99 ± 1.00 |
| foot | width at the ball of the foot | cm | 8.69 ± 0.53 | 10.03 ± 0.62 |
| heel | heel width | cm | 5.44 ± 0.41 | 6.07 ± 0.40 |

### Arch height with and without weight (US)

US adults; n counts feet, not people. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC2553777>)

Measured to the top of the foot at half its length, so it includes the thickness of the foot. The foot flattens by about 1 cm when loaded.

| part | measure | unit | women adult (mean 26.3 for all), n=310 | men adult (mean 26.3 for all), n=220 |
|---|---|---|---:|---:|
| foot | foot length (heel to big toe tip) | cm | 23.73 ± 1.47 | 26.36 ± 1.71 |
| arch | top of the arch above the floor, standing on both feet | cm | 6.20 ± 0.49 | 6.90 ± 0.50 |
| arch | top of the arch above the sole line, sitting with no weight | cm | 7.17 ± 0.52 | 7.91 ± 0.53 |

## 4. Hair

Growth direction is thin in the literature. Only the crown whorl and the hairline have numbers.

### Hair density and strand width by scalp area (Thailand)

Thai adults, trichoscopy. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC7035527>)

| part | measure | unit | women adult (mean 37.9 for all), n=160 | men adult (mean 37.9 for all), n=79 |
|---|---|---|---:|---:|
| scalp front | hair density | hairs/cm2 | 153.9 ± 13.5 | 155.2 ± 15.7 |
| scalp crown | hair density | hairs/cm2 | 162.6 ± 12.9 | 163.5 ± 14.1 |
| scalp sides | hair density | hairs/cm2 | 133.2 ± 14.2 | 134.6 ± 16.7 |
| scalp back | hair density | hairs/cm2 | 160.1 ± 13.6 | 161.3 ± 15.5 |
| scalp front | hair strand width | um | 81.2 ± 5.1 | 81.3 ± 4.4 |
| scalp crown | hair strand width | um | 80.7 ± 6.3 | 81.1 ± 6.5 |
| scalp sides | hair strand width | um | 80.3 ± 4.7 | 80.2 ± 5.8 |
| scalp back | hair strand width | um | 80.1 ± 6.9 | 80.1 ± 3.6 |

### Hair density by ancestry (US)

New York adults with healthy scalps, trichoscopy. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC6219221>)

The ancestry label sits in the age column because the CSV has no other column for it.

| part | measure | unit | both 18-65 (mean 34.7), European ancestry, n=23 | both 18-65 (mean 40.2), Hispanic, n=99 | both 18-65 (mean 41.9), African ancestry, n=44 |
|---|---|---|---:|---:|---:|
| scalp front | hair density | hairs/cm2 | 230 ± 33 | 174 ± 32 | 160 ± 27 |
| scalp crown | hair density | hairs/cm2 | 226 ± 20 | 178 ± 33 | 149 ± 23 |
| scalp back | hair density | hairs/cm2 | 214 ± 28 | 169 ± 31 | 148 ± 25 |

### Hair density with age (Thailand)

Thai adults, trichoscopy, front of scalp. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC7035527>)

| part | measure | unit | both 20s (mean 25.8), n=78 | both 40s (mean 43.8), n=45 | both 60s (mean 67.4), n=18 |
|---|---|---|---:|---:|---:|
| scalp front | hair density by age | hairs/cm2 | 156.2 ± 12.8 | 154.1 ± 10.2 | 146.7 ± 14.5 |

### Hairline position (Japan)

Japanese adults. Spread: brackets or 'to' are the lowest and highest seen. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC8367035>)

| part | measure | unit | women 20-39 (mean 35.2), n=334 | men 22-39 (mean 35.1), n=122 |
|---|---|---|---:|---:|
| hairline | forehead height (glabella to middle of the hairline) | cm | 6.2 (2 to 8.5) | 6.65 (2.7 to 9.5) |
| hairline | width between the temple corners of the hairline | cm | 14.9 (9 to 23.5) | 15.8 (12 to 23) |
| hairline | outer eye corner to the temple hairline | cm | 4.2 (2 to 7) | 4.4 (2 to 8) |

### Hairline shape, share of people (Japan)

Japanese adults. Spread: no spread in source. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC8367035>)

A share of people has no spread.

| part | measure | unit | women 20-39 (mean 35.2), n=334 | men 22-39 (mean 35.1), n=122 |
|---|---|---|---:|---:|
| hairline | people with a straight hairline | % | 36.1 | 45.9 |
| hairline | people with a round hairline | % | 38.5 | 10.7 |
| hairline | people with an M-shaped hairline | % | 18.2 | 42.6 |
| hairline | people with a triangular hairline | % | 7.2 | 0.82 |
| hairline | people with a widow's peak | % | 29.6 | 32.8 |

### Crown whorl direction (Germany)

German children. Spread: no spread in source. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC5848856>)

A share of people has no spread. The percentages apply to children with one whorl.

| part | measure | unit | both children, n=519 |
|---|---|---|---:|
| crown whorl | whorls turning clockwise | % | 83.9 |
| crown whorl | whorls sitting right of the middle | % | 70.8 |

### Front hairline exit angle (surgical cuts, weak evidence)

5 hair transplant patients; angle of the cuts the surgeon made, not of natural hair. Spread: brackets or 'to' are the lowest and highest seen. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC5939005>)

| part | measure | unit | sex not given adult, n=5 |
|---|---|---|---:|
| hairline | angle between hair and skin at the front hairline, first method | deg | 17.42 (14.3 to 23.1) |
| hairline | angle between hair and skin at the front hairline, second method | deg | 9.56 (8.6 to 11.3) |

## 5. Movement

**Sign rule for this section:** 0 is standing straight. Hip bend forward, knee bend and shin over foot (toes up) are positive. Hip behind the body and pointed toes are negative. The 5.95 m/s table is the one exception and says so.

**Speeds:** the real speed is in every table title. Exact 1.4 and 3.0 m/s data exists only for some joints.

### Walking: joint angles through the cycle at 1.28 m/s

11 men and 9 women, healthy; own speed 1.278 (SD 0.112) m/s. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC4016931/table/tab3>)

Slightly slower than the 1.4 m/s asked for. The percentages come from the timing table below, a different and older group. One ankle row of the source was left out because its sign contradicts its label.

| part | measure | unit | both mean 27.9, n=20 |
|---|---|---|---:|
| stride | stride length (two steps) | cm | 141.2 ± 8.7 |
| stride | time for one stride | s | 1.1 ± 0.1 |
| foot | part of the stride with the foot in the air | % | 39.7 ± 1.7 |
| hip | hip bend at heel strike (0%) | deg | 30.9 ± 5.9 |
| hip | hip furthest back in stance (about 53%) | deg | -9.4 ± 5.7 |
| hip | hip at toe-off (about 60 to 63%) | deg | -3.1 ± 6.1 |
| hip | hip furthest forward in swing (about 91%) | deg | 32.6 ± 5.4 |
| knee | knee bend at heel strike (0%) | deg | 4.5 ± 3.5 |
| knee | knee bend while loading (about 13%) | deg | 16.0 ± 5.9 |
| knee | knee straightest in stance (about 40%) | deg | 4.3 ± 3.8 |
| knee | knee bend at toe-off (about 60 to 63%) | deg | 38.9 ± 6.2 |
| knee | knee bend, biggest in swing (about 72%) | deg | 64.9 ± 5.6 |
| ankle | ankle at heel strike (0%) | deg | 2.6 ± 4.2 |
| ankle | ankle, foot slaps flat (about 6%) | deg | -2.6 ± 3.9 |
| ankle | ankle, shin furthest over foot (about 45%) | deg | 15.9 ± 4.1 |
| ankle | ankle at toe-off (about 60 to 63%) | deg | -10.4 ± 5.4 |
| pelvis | pelvis forward tilt, biggest | deg | 10.3 ± 4.4 |

### Walking: when each peak happens (percent of the stride)

19 women and 33 men, over ground, own speed 1.10 (SD 0.20) m/s. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC2725196>)

Older adults walking slowly, so toe-off comes a little later than in a fast young walk.

| part | measure | unit | both 60-92 (mean 72.9), n=52 |
|---|---|---|---:|
| foot | toe leaves the ground | % of stride | 63.39 ± 1.64 |
| hip | hip furthest back | % of stride | 52.90 ± 1.93 |
| hip | hip furthest forward in swing | % of stride | 90.81 ± 4.82 |
| knee | first knee bend peak (loading) | % of stride | 13.39 ± 1.99 |
| knee | knee straightest in stance | % of stride | 40.21 ± 4.25 |
| knee | biggest knee bend (swing) | % of stride | 71.84 ± 1.98 |
| ankle | foot flat peak | % of stride | 5.72 ± 1.88 |
| ankle | shin furthest over foot | % of stride | 44.89 ± 3.46 |
| ankle | toes pointed most (push off) | % of stride | 63.61 ± 4.42 |

### Walking: knee at exactly 1.4 m/s

5 women and 5 men per group, treadmill; the source counts bend as negative, signs flipped here. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC6447628>)

| part | measure | unit | both mean 22.8, n=10 | both mean 50.7, n=10 |
|---|---|---|---:|---:|
| knee | knee bend at foot contact | deg | 0.53 ± 4.60 | 7.16 ± 4.62 |
| knee | knee bend at toe-off | deg | 40.37 ± 3.95 | 40.95 ± 6.22 |
| knee | knee bend, biggest in the cycle | deg | 67.32 ± 5.61 | 68.81 ± 4.29 |
| knee | knee straightest in the cycle (negative = past straight) | deg | -1.43 ± 3.90 | 2.87 ± 2.38 |

### Walking: spine at 1.4 m/s

men, control group, 1.42 (SD 0.09) m/s; upper body against pelvis, total movement per stride. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC5844821>)

| part | measure | unit | men mean 28.0, n=26 |
|---|---|---|---:|
| spine | forward and back bend, total movement | deg | 2.8 ± 0.9 |
| spine | side bend, total movement | deg | 12.1 ± 3.3 |
| spine | twist, total movement | deg | 15.3 ± 4.3 |

### Walking: arms at 1.5 m/s

men, treadmill at 5.4 km/h. Spread: ± is SD. [Source](<https://www.mdpi.com/2076-3417/15/12/6593>)

| part | measure | unit | men mean 24.3, n=20 |
|---|---|---|---:|
| shoulder | forward and back swing, total movement | deg | 28.4 ± 8.5 |
| elbow | bend and straighten, total movement | deg | 15.9 ± 6.9 |

### Walking: step length and ground time worked out

**ESTIMATE, not measured.** Worked out from: half the measured stride length; 100% minus the measured swing share; that share times the stride time. [Source of the base numbers](<https://pmc.ncbi.nlm.nih.gov/articles/PMC4016931/table/tab3>)

| part | measure | unit | both mean 27.9 |
|---|---|---|---:|
| stride | step length (half the stride) | cm | 70.6 |
| foot | part of the stride with the foot on the ground | % | 60.3 |
| foot | time each foot is on the ground | s | 0.66 |

### Running 3 m/s: knee at exactly 3.0 m/s

5 women and 5 men, treadmill; signs flipped so bend is positive. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC6447628>)

| part | measure | unit | both mean 22.8, n=10 |
|---|---|---|---:|
| knee | knee bend at foot contact | deg | 13.59 ± 6.23 |
| knee | knee bend at toe-off | deg | 15.29 ± 6.43 |
| knee | knee bend, biggest in the cycle | deg | 104.06 ± 11.75 |
| knee | knee straightest in the cycle | deg | 8.94 ± 4.99 |

### Running 3 m/s: step and flight

heel-strike runners; 47 runners in the study, 37 men and 10 women. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC8593104>)

| part | measure | unit | both mean 27.8, n=31 |
|---|---|---|---:|
| stride | step length | m | 1.07 ± 0.07 |
| foot | time in the air between steps | ms | 82 ± 25 |

### Running 3 m/s: time on the ground

87 men and 28 women, recreational runners at 11 km/h. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC9760857>)

| part | measure | unit | both mean 30, n=115 |
|---|---|---|---:|
| foot | time each foot is on the ground | ms | 250 ± 19 |

### Running 2.5 m/s: hip, knee, ankle peaks

regular runners, treadmill, public data set; sex and age not in the text. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC5426356>)

| part | measure | unit | sex not given adult, n=28 |
|---|---|---|---:|
| hip | hip furthest forward | deg | 43.75 ± 6.06 |
| hip | hip furthest back | deg | -3.58 ± 4.85 |
| knee | knee bend, biggest in the cycle | deg | 93.52 ± 10.36 |
| ankle | shin furthest over foot | deg | 26.36 ± 2.93 |
| ankle | toes pointed most | deg | -16.62 ± 5.50 |
| stride | stride length (two steps) | m | 1.86 ± 0.11 |

### Running 3.5 m/s: hip, knee, ankle peaks

regular runners, treadmill, public data set; sex and age not in the text. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC5426356>)

| part | measure | unit | sex not given adult, n=28 |
|---|---|---|---:|
| hip | hip furthest forward | deg | 52.76 ± 5.75 |
| hip | hip furthest back | deg | -7.95 ± 4.58 |
| knee | knee bend, biggest in the cycle | deg | 108.68 ± 10.65 |
| ankle | shin furthest over foot | deg | 26.54 ± 2.49 |
| ankle | toes pointed most | deg | -20.47 ± 4.71 |
| stride | stride length (two steps) | m | 2.46 ± 0.15 |

### Running 4.5 m/s: hip, knee, ankle peaks

regular runners, treadmill, public data set; sex and age not in the text. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC5426356>)

| part | measure | unit | sex not given adult, n=28 |
|---|---|---|---:|
| hip | hip furthest forward | deg | 60.50 ± 6.06 |
| hip | hip furthest back | deg | -11.75 ± 4.78 |
| knee | knee bend, biggest in the cycle | deg | 119.12 ± 10.37 |
| ankle | shin furthest over foot | deg | 26.79 ± 2.51 |
| ankle | toes pointed most | deg | -23.17 ± 4.72 |
| stride | stride length (two steps) | m | 2.96 ± 0.20 |

### Running 3 m/s: hip and ankle worked out

**ESTIMATE, not measured.** Worked out from: the halfway point between the measured 2.5 and 3.5 m/s values. [Source of the base numbers](<https://pmc.ncbi.nlm.nih.gov/articles/PMC5426356>)

| part | measure | unit | sex not given adult |
|---|---|---|---:|
| hip | hip furthest forward | deg | 48.3 |
| hip | hip furthest back | deg | -5.8 |
| ankle | shin furthest over foot | deg | 26.5 |
| ankle | toes pointed most | deg | -18.5 |

### Running 6 m/s: whole body at 5.95 m/s

men, first lap of a 5 km road race, 21.43 (SD 0.93) km/h; angles exactly as printed in the source. Spread: ± is SD. [Source](<https://eprints.glos.ac.uk/8390/1/8390-Bissas-%282011%29-Kinematic-variations-due-to-changes.pdf>)

Trained racers, not average people. Knee and ankle use a different convention from the other tables: as bend, the knee is 22 at contact and 16 at toe-off, the ankle about 6 and about -18. The source does not say whether the elbow number is the bend or the inside angle.

| part | measure | unit | men adult racers, n=10 |
|---|---|---|---:|
| stride | step length | m | 1.86 ± 0.09 |
| foot | time each foot is on the ground | s | 0.18 ± 0.01 |
| foot | time in the air between steps | s | 0.13 ± 0.02 |
| hip | hip bend at foot contact | deg | 25 ± 5 |
| hip | hip at toe-off | deg | -20 ± 5 |
| knee | inside knee angle at foot contact (180 = straight) | deg | 158 ± 4 |
| knee | inside knee angle at toe-off (180 = straight) | deg | 164 ± 4 |
| ankle | inside ankle angle at foot contact (about 110 = standing) | deg | 104 ± 4 |
| ankle | inside ankle angle at toe-off (about 110 = standing) | deg | 128 ± 5 |
| shoulder | upper arm at foot contact (negative = behind the body) | deg | -46 ± 4 |
| shoulder | upper arm at toe-off (positive = in front) | deg | 26 ± 5 |
| elbow | elbow angle at foot contact, as printed in the source | deg | 70 ± 13 |
| elbow | elbow angle at toe-off, as printed in the source | deg | 60 ± 9 |

### Running: ground time and stride at three speeds

5 men and 4 women, trained runners, over ground; the speed is in the measure name. Spread: ± is SD. [Source](<https://cob.silverchair.com/jeb/article-pdf/215/11/1944/1445059/1944.pdf>)

| part | measure | unit | both mean 27.7 |
|---|---|---|---:|
| foot | time each foot is on the ground at 3.49 m/s (n=9) | s | 0.243 ± 0.022 |
| foot | time each foot is on the ground at 5.17 m/s (n=9) | s | 0.188 ± 0.015 |
| foot | time each foot is on the ground at 6.96 m/s (n=8) | s | 0.145 ± 0.009 |
| stride | stride length (two steps) at 3.49 m/s (n=9) | m | 2.62 ± 0.10 |
| stride | stride length (two steps) at 5.17 m/s (n=9) | m | 3.42 ± 0.13 |
| stride | stride length (two steps) at 6.96 m/s (n=8) | m | 3.99 ± 0.22 |

### Running 6 m/s: swing knee worked out

**ESTIMATE, not measured.** Worked out from: the measured 2.5 to 4.5 m/s series flattens out (15.2 then 10.4 degrees per extra 1 m/s), so 5 degrees per extra 1 m/s was added from 4.5 to 6; rough. [Source of the base numbers](<https://pmc.ncbi.nlm.nih.gov/articles/PMC5426356>)

Use with care: no table with a measured value near 6 m/s was found.

| part | measure | unit | sex not given adult |
|---|---|---|---:|
| knee | knee bend, biggest in the cycle | deg | 127 |

### Standing up: joint angles at each moment (older women)

healthy women, seat at knee height. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC11989561>)

| part | measure | unit | women mean 71.9, n=17 |
|---|---|---|---:|
| hip | hip bend, seated at the start | deg | 72.2 ± 5.3 |
| knee | knee bend, seated at the start | deg | 88.4 ± 5.8 |
| ankle | ankle bend, seated at the start | deg | 12.0 ± 8.3 |
| hip | hip bend, end of the forward lean | deg | 95.5 ± 10.0 |
| knee | knee bend, end of the forward lean | deg | 82.8 ± 6.0 |
| ankle | ankle bend, end of the forward lean | deg | 16.8 ± 7.5 |
| hip | hip bend, body starts to rise | deg | 86.7 ± 10.1 |
| knee | knee bend, body starts to rise | deg | 76.2 ± 6.0 |
| ankle | ankle bend, body starts to rise | deg | 20.1 ± 8.5 |
| hip | hip bend, standing | deg | -1.0 ± 4.9 |
| knee | knee bend, standing | deg | 7.8 ± 5.0 |
| ankle | ankle bend, standing | deg | 4.2 ± 6.7 |
| whole body | time leaning forward | s | 0.62 ± 0.09 |
| whole body | time leaving the seat | s | 0.19 ± 0.12 |
| whole body | time straightening up | s | 0.99 ± 0.25 |
| whole body | total time to stand up | s | 1.80 ± 0.33 |

### Standing up: angles as the seat is left (young adults)

15 men and 1 woman, no handrail. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC4514829>)

| part | measure | unit | both mean 23.2, n=16 |
|---|---|---|---:|
| hip | hip bend as the seat is left | deg | 93.3 ± 9.0 |
| knee | knee bend as the seat is left | deg | 82.7 ± 7.4 |
| ankle | ankle bend as the seat is left | deg | 9.0 ± 4.6 |

### Standing up: trunk lean and time by seat height

6 men and 2 women. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC3995647>)

| part | measure | unit | both mean 26, n=8 |
|---|---|---|---:|
| spine | biggest forward lean of the trunk, 40 cm seat | deg | 34.6 ± 2.0 |
| spine | biggest forward lean of the trunk, 50 cm seat | deg | 28.6 ± 5.7 |
| whole body | time to stand up, 40 cm seat | s | 1.6 ± 0.2 |
| whole body | time to stand up, 50 cm seat | s | 1.6 ± 0.2 |

### Sitting down against standing up: time (older adults)

16 men and 12 women, healthy. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC8074617>)

The paper's discussion gives 2.86 for sitting down; the value here is the one in its results.

| part | measure | unit | both mean 69.5, n=28 |
|---|---|---|---:|
| whole body | time to sit down | s | 2.93 ± 0.66 |
| whole body | time to stand up | s | 2.17 ± 0.31 |

### Sitting down: knee (young adults)

6 men and 6 women, own speed. Spread: ± is SD. [Source](<https://www.frontiersin.org/journals/human-neuroscience/articles/10.3389/fnhum.2024.1399179/pdf>)

| part | measure | unit | both mean 21.5, n=12 |
|---|---|---|---:|
| knee | knee bend travelled while sitting down | deg | 73.40 ± 9.26 |

## 6. Animals

Species are named in each table title. The eagle is the golden eagle, except where the table says otherwise.

### Wolf: body size, species range

Heptner and Naumov, Mammals of the Soviet Union, vol. 2 part 1a, p. 174; sample size not given. Spread: brackets or 'to' are the lowest and highest seen. [Source](<https://archive.org/details/mammalsofsov211998gept>)

The book gives ranges with no average here.

| part | measure | unit | sex not given adult |
|---|---|---|---:|
| body | shoulder height, usual range (can reach 100) | cm | 80 to 85 |
| body | head and body length | cm | 105 to 160 |
| ear | ear height, species range | mm | 110 to 190 |

### Wolf: ear, foot and body in one population (Taimyr)

Taimyr tundra wolves caught in 1961, same book p. 183; 11 males, number of females not given. Spread: brackets or 'to' are the lowest and highest seen. [Source](<https://archive.org/details/mammalsofsov211998gept>)

| part | measure | unit | female adult | male adult |
|---|---|---|---:|---:|
| ear | ear height | cm | 12 (11 to 13) | 12.7 (11 to 13) |
| hind foot | hind foot length | cm | 25 (23 to 27) | 26.0 (25 to 29) |
| body | head and body length | cm | 121.3 (112 to 129) | 127.7 (123 to 146) |
| tail | tail length | cm | 42.6 (40 to 45) | 44.4 (42 to 48) |

### Wolf: skull (Poland, Carpathians)

Polish Carpathian wolves; n is for length, fewer for height. Spread: ± is SD. [Source](<https://rcin.org.pl/Content/12112/BI002_2613_Cz-40-2_Acta-T38-nr21-253-262_o.pdf>)

| part | measure | unit | female adult, n=29 | male adult, n=49 |
|---|---|---|---:|---:|
| skull | skull length (condylobasal) | mm | 226.1 ± 5.8 | 242.1 ± 9.4 |
| skull | skull width at the cheekbones | mm | 131.3 ± 6.0 | 142.6 ± 7.5 |
| skull | skull height | mm | 80.7 ± 2.6 | 85.0 ± 4.0 |

### Wolf: leg bones worked out

**ESTIMATE, not measured.** Worked out from: e raised to the modern wolf averages printed as natural logs in Table 2 (5.418, 5.484, 5.521), which the authors had already adjusted for bone thickness. [Source of the base numbers](<https://par.nsf.gov/servlets/purl/10218474>)

| part | measure | unit | both sexes adult |
|---|---|---|---:|
| front leg | upper arm bone length (humerus) | mm | 225.4 |
| hind leg | thigh bone length (femur) | mm | 240.8 |
| hind leg | shin bone length (tibia) | mm | 249.9 |

### Wolf: guard hair length by body area

museum fur guide listing single pelts and older reports; sample size not given. Spread: brackets or 'to' are the lowest and highest seen. [Source](<https://alaskafurid.wordpress.com/2009/11/02/wolf>)

A compiled guide, not a study: weaker evidence than the rest.

| part | measure | unit | sex not given adult |
|---|---|---|---:|
| back | guard hair length | mm | 100 to 145 |
| mane | guard hair length | mm | 120 to 150 |
| sides | guard hair length | mm | 72 to 100 |
| belly | guard hair length | mm | 24 to 96 |
| forehead | guard hair length | mm | 25 to 30 |
| tail tip | guard hair length | mm | 95 to 100 |
| top of paw | guard hair length, one pelt | mm | 20 |

### Lion: body size

University of the Free State predator page, averages, sample size not given. Spread: no spread in source. [Source](<https://www.ufs.ac.za/natagri/departments-and-divisions/animal-science-home/alpru/alpru-home/unlisted-pages/predator-species/lion>)

| part | measure | unit | female adult | male adult |
|---|---|---|---:|---:|
| body | shoulder height | mm | 1050 | 1200 |
| body | total length with tail | mm | 2425 | 2775 |
| tail | tail length | mm | 850 | 975 |

### Lion: skull

museum skulls, larger subgroup by neck hole height; n not given per subgroup, 130 females and 169 males in all. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC3981823>)

| part | measure | unit | female adult and subadult | male adult and subadult |
|---|---|---|---:|---:|
| skull | skull length | mm | 295.95 ± 14.02 | 355.09 ± 21.09 |
| skull | skull width at the cheekbones | mm | 195.16 ± 14.38 | 229.92 ± 24.48 |

### Lion: front leg bones (Nigeria)

both sexes together, right side. Spread: SE is the error of the mean, not the spread between animals. [Source](<https://www.intjmorphol.com/wp-content/uploads/2021/03/art_07_3921.pdf>)

The source mixes up its forearm bone labels (31.23 and 34.97 cm), so those two were left out.

| part | measure | unit | both sexes adult, n=4 |
|---|---|---|---:|
| front leg | shoulder blade length (scapula) | cm | 25.98 (SE 0.94) |
| front leg | upper arm bone length (humerus) | cm | 28.62 (SE 1.23) |
| front leg | elbow point length (olecranon) | cm | 9.17 (SE 0.53) |

### Lion: leg length and share of each segment

captive lions, about 167 kg, sex not separated. Spread: SE is the error of the mean, not the spread between animals. [Source](<https://scispace.com/pdf/interspecific-scaling-of-the-morphology-and-posture-of-the-1vzah5q11e.pdf>)

| part | measure | unit | both sexes adult, n=3 |
|---|---|---|---:|
| front leg | front leg length, sum of segments | cm | 69 (SE 1) |
| hind leg | hind leg length, sum of segments | cm | 82 (SE 1) |
| front leg | upper arm share of front leg | % | 37.4 (SE 0.5) |
| front leg | forearm share of front leg | % | 34.9 (SE 1.1) |
| front leg | paw bone share of front leg (metacarpals) | % | 15.0 (SE 0.4) |
| front leg | toe share of front leg | % | 12.8 (SE 0.6) |
| hind leg | thigh share of hind leg | % | 36.4 (SE 0.9) |
| hind leg | shin share of hind leg | % | 37.3 (SE 0.6) |
| hind leg | foot bone share of hind leg (metatarsals) | % | 16.7 (SE 0.4) |
| hind leg | toe share of hind leg | % | 9.7 (SE 0.3) |

### Lion: remaining leg bones worked out

**ESTIMATE, not measured.** Worked out from: measured leg length times the measured share of each segment. [Source of the base numbers](<https://scispace.com/pdf/interspecific-scaling-of-the-morphology-and-posture-of-the-1vzah5q11e.pdf>)

These lions were smaller than the four in the bone study, so do not mix the two tables in one skeleton.

| part | measure | unit | both sexes adult |
|---|---|---|---:|
| front leg | forearm length | cm | 24.1 |
| front leg | paw bone length (metacarpals) | cm | 10.4 |
| hind leg | thigh length (femur) | cm | 29.8 |
| hind leg | shin length (tibia) | cm | 30.6 |
| hind leg | foot bone length (metatarsals) | cm | 13.7 |

### Lion: mane

Heptner and Sludskii, Mammals of the Soviet Union, vol. 2 part 2, p. 84; old males, sample size not given. Spread: no spread in source. [Source](<https://archive.org/details/mammalsofsov221992gept>)

The body coat is described only as short, with no number.

| part | measure | unit | male old adult |
|---|---|---|---:|
| mane | mane hair length, longest | cm | up to 40 |

### Brown bear: height and fur length

Heptner and Naumov, vol. 2 part 1a, pp. 605 to 612; largest race; sample size not given. Spread: brackets or 'to' are the lowest and highest seen. [Source](<https://archive.org/details/mammalsofsov211998gept>)

| part | measure | unit | male old adult |
|---|---|---|---:|
| body | shoulder height, largest race | cm | 120 to 135 |
| body | head and body length, largest race | cm | 245 to 255 |

### Brown bear: winter fur by body area

Heptner and Naumov, vol. 2 part 1a, citing Ognev, Middle Russian bears; sample size not given. Spread: no spread in source. [Source](<https://archive.org/details/mammalsofsov211998gept>)

| part | measure | unit | sex not given adult |
|---|---|---|---:|
| back | winter hair length, middle of the back | mm | 55 |
| shoulders | winter hair length, between the shoulder blades | mm | 85 |
| rump | winter hair length, rear of the back | mm | 90 |
| thighs | winter hair length | mm | 85 |
| forehead | winter hair length | mm | 32 |

### Brown bear: skull (Hokkaido)

southern Hokkaido bears; n is for length. Spread: ± is SD. [Source](<https://eprints.lib.hokudai.ac.jp/repo/huscap/all/44439/JMSJ17-1_27-47.pdf>)

| part | measure | unit | female 11 and over, n=26 | male 11 and over, n=15 |
|---|---|---|---:|---:|
| skull | skull length (greatest) | mm | 292.7 ± 9.27 | 360.5 ± 13.31 |
| skull | skull width at the cheekbones | mm | 170.5 ± 7.29 | 214.7 ± 12.58 |

### Brown bear: skull (Croatia)

Croatian bears; n is for length; the table header says cm, but the sizes only make sense in mm. Spread: ± is SD. [Source](<https://hrcak.srce.hr/file/66430>)

| part | measure | unit | female adult, n=13 | male adult, n=20 |
|---|---|---|---:|---:|
| skull | skull length (greatest) | mm | 287.0 ± 13.3 | 338.8 ± 15.8 |
| skull | skull width at the cheekbones | mm | 164.8 ± 12.8 | 204.4 ± 17.0 |

### Brown bear: leg bones of single animals

one skeleton per column (n=1), published 1957. Spread: no spread in source. [Source](<https://www.app.pan.pl/archive/published/app02/app02-183.pdf>)

Three single skeletons, not an average. The male is a young adult and smaller than the female.

| part | measure | unit | female adult, skeleton KE 42, n=1 | male young adult, Wroclaw skeleton, n=1 | sex not given adult, skeleton KE 55, n=1 |
|---|---|---|---:|---:|---:|
| front leg | upper arm bone length (humerus) | mm | 357 | 302 | 330 |
| front leg | forearm bone length (radius) | mm | 307 | 262 | 290 |
| hind leg | thigh bone length (femur) | mm | 395 | 342 | 396 |
| hind leg | shin bone length (tibia) | mm | 302 | 258 | 300 |

### Brown bear: shin (4 males)

males, CT, right side. Spread: ± is SD. [Source](<https://journals.viamedica.pl/folia_morphologica/article/download/FM.a2019.0125/49621>)

The paper prints 12.81 as the spread in another place.

| part | measure | unit | male adult, n=4 |
|---|---|---|---:|
| hind leg | shin bone length (tibia), CT | mm | 268.97 ± 25.62 |
| hind leg | outer shin bone length (fibula) | mm | 249.16 ± 27 |

### Horse: height and leg bones by build

riding horses in Japan (Quarter Horse, Thoroughbred, Anglo-Arab, Japanese breeds, crosses); measured between skin markers on photographs. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC4019204>)

Marker to marker on the skin, so not exact bone lengths.

| part | measure | unit | sex not given adult, short and narrow, n=9 | sex not given adult, tall and narrow, n=13 | sex not given adult, tall and wide, n=5 |
|---|---|---|---:|---:|---:|
| body | height at the withers | cm | 136.8 ± 6.00 | 158.4 ± 5.87 | 163.8 ± 7.28 |
| front leg | shoulder blade length (scapula) | cm | 46.1 ± 3.49 | 49.3 ± 3.01 | 53.8 ± 5.02 |
| front leg | upper arm length (humerus) | cm | 25.5 ± 1.90 | 30.0 ± 1.24 | 31.2 ± 3.88 |
| front leg | forearm length (radius) | cm | 32.2 ± 1.73 | 38.3 ± 2.15 | 40.3 ± 1.94 |
| front leg | front cannon length (metacarpus) | cm | 20.1 ± 1.87 | 23.2 ± 1.20 | 23.8 ± 1.72 |
| hind leg | thigh length (femur) | cm | 33.8 ± 2.54 | 35.0 ± 2.61 | 35.6 ± 3.00 |
| hind leg | shin length (tibia) | cm | 44.8 ± 4.37 | 50.1 ± 2.83 | 55.2 ± 3.74 |
| hind leg | hind cannon length (metatarsus) | cm | 24.8 ± 2.28 | 28.8 ± 2.99 | 31.9 ± 2.88 |

### Horse: ear, head and height (Menorca breed)

Purebred Menorca horses. Spread: ± is SD. [Source](<https://aab.copernicus.org/articles/56/367/2013/aab-56-367-2013.pdf>)

| part | measure | unit | female adult, n=147 | male adult, n=200 |
|---|---|---|---:|---:|
| ear | ear length | m | 0.17 ± 0.01 | 0.16 ± 0.01 |
| head | head length | m | 0.60 ± 0.02 | 0.61 ± 0.02 |
| body | height at the withers | m | 1.57 ± 0.04 | 1.62 ± 0.04 |

### Horse: skull (Standardbred type)

Standardbred-type skulls. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC7341236>)

| part | measure | unit | sex not given adult, n=12 |
|---|---|---|---:|
| skull | skull length | cm | 53.6 ± 2.6 |
| skull | skull width at the cheekbones | cm | 22.6 ± 1.8 |
| skull | lower jaw depth | cm | 27.2 ± 1.1 |

### Horse: coat length on the neck by season (UK native breeds)

6 females and 10 males, middle of the neck. Spread: ± is SD. [Source](<https://pmc.ncbi.nlm.nih.gov/articles/PMC5900864>)

| part | measure | unit | both sexes adult, n=16 |
|---|---|---|---:|
| neck coat | coat hair length, summer | mm | 12.15 ± 4.12 |
| neck coat | coat hair length, autumn | mm | 30.25 ± 7.21 |
| neck coat | coat hair length, winter | mm | 47.00 ± 10.72 |
| neck coat | coat hair length, spring | mm | 39.96 ± 12.43 |

### Horse: body coat, light and native breed

mares, Poland. Spread: ± is SD. [Source](<http://www.ejpau.media.pl/volume21/issue4/art-02.html>)

| part | measure | unit | female adult, Arab, n=10 | female adult, Hucul, n=10 |
|---|---|---|---:|---:|
| body coat | coat hair length, summer | mm | 11.85 ± 1.64 | 13.19 ± 1.26 |
| body coat | outer hair length, winter | mm | 33.65 ± 5.95 | 44.29 ± 4.13 |
| body coat | under hair length, winter | mm | 22.88 ± 3.92 | 23.93 ± 2.25 |

### Golden eagle: wings, tail, claw, beak

western North America, birds of known sex, all ages; n varies from 13 to 43 by measure. Spread: ± is SD. [Source](<https://scholarworks.montana.edu/server/api/core/bitstreams/580e8dd9-30d9-4709-a1f9-9eebf248b5d0/content>)

| part | measure | unit | female all ages | male all ages |
|---|---|---|---:|---:|
| wing | wingspan | cm | 207.6 ± 6.35 | 193.4 ± 8.50 |
| wing | folded wing length (wing chord) | cm | 62.6 ± 1.85 | 58.9 ± 1.51 |
| tail | tail length | cm | 34.8 ± 1.64 | 32.2 ± 1.29 |
| head | head length with beak | mm | 124.4 ± 2.60 | 115.7 ± 2.01 |
| beak | beak length along the top | mm | 47.3 ± 2.36 | 42.6 ± 1.86 |
| beak | beak depth | mm | 30.1 ± 0.83 | 28.2 ± 0.85 |
| foot | back claw length | mm | 55.5 ± 2.02 | 49.4 ± 1.62 |
| foot | lower leg width, side view | mm | 16.1 ± 1.14 | 13.9 ± 0.93 |

### Golden eagle: bones

museum skeletons, 9 to 10 females and 10 to 11 males per bone. Spread: brackets or 'to' are the lowest and highest seen. [Source](<https://rbcm.ca/Natural_History/Bones/Species-Pages/GOEA.htm>)

| part | measure | unit | female adult, n=10 | male adult, n=11 |
|---|---|---|---:|---:|
| skull | skull length | mm | 119.03 (113.87 to 122.21) | 113.51 (109.30 to 117.02) |
| wing | upper wing bone length (humerus) | mm | 194.97 (181.60 to 204.50) | 183.75 (176.90 to 195.40) |
| wing | forearm bone length (ulna) | mm | 223.58 (211.60 to 233.30) | 211.95 (203.80 to 221.90) |
| wing | hand bone length (carpometacarpus) | mm | 107.73 (100.55 to 112.95) | 101.57 (94.94 to 107.69) |
| leg | thigh bone length (femur) | mm | 131.05 (124.75 to 135.56) | 123.13 (118.52 to 126.88) |
| leg | shin bone length (tibiotarsus) | mm | 171.34 (166.40 to 176.10) | 165.03 (158.50 to 169.90) |
| leg | lower leg bone length (tarsometatarsus) | mm | 102.98 (97.79 to 106.87) | 100.21 (95.89 to 104.67) |

### Eagle: feather length

feather identification guide; wing feather ranges cover golden and bald eagles together; sample size not given. Spread: brackets or 'to' are the lowest and highest seen. [Source](<https://www.originalwisdom.com/wp-content/uploads/bsk-pdf-manager/2019/03/Trail_2014_Identification-of-bald-and-golden-eagle-feathers.pdf>)

| part | measure | unit | sex not given adult |
|---|---|---|---:|
| tail | tail feather length | cm | 30 to 38 |
| wing | outer wing feather length (primaries) | cm | 32 to 54 |
| wing | inner wing feather length (secondaries) | cm | 26 to 36 |

## 7. Ten things that make a 3D head, hand or animal look fake

The choice and the order are judgement. No published ranking was found. Every number below comes from the tables above.

1. **Eyes open too wide and too round.** Eye opening height. About 9.90 mm high and 27.89 mm wide in young women, 9.76 by 29.14 mm in young men. That is close to a third as high as it is wide.
2. **Ears glued flat to the head, or too small.** Ear angle and ear height. The angle from the head is about 22.9 degrees in men and 23.2 in women. The rim stands 17.6 mm off the head in men. Height is 6.44 cm in men 18 to 30.
3. **Age shown with wrinkles only.** Red lip height, philtrum and ear height. In men, both red lips together go from 14.68 mm (20 to 40) to 9.17 mm (61 to 83), the philtrum grows from 16.76 to 19.63 mm, and the ear from 6.44 to 7.17 cm.
4. **Neck too thin for the head.** Neck circumference. 394.92 mm in young men and 325.97 mm in young women, against head circumferences of 572.81 and 556.30 mm.
5. **Finger segments all the same length.** Finger bone lengths. A man's index finger goes 37.9, 22.1, 15.8 mm from the knuckle out. Each segment is clearly shorter than the one before.
6. **Knuckles placed at the web of the fingers.** Finger length on the back against the palm side. A man's index finger is 100.26 mm from knuckle to tip on the back, but only 70.80 mm from crease to tip on the palm. The bend belongs about 3 cm behind the web.
7. **Fists with stiff, unstretched skin.** Skin stretch and joint bend. The middle joint of the index finger bends about 104 degrees, and the skin over that joint stretches by about 45.0%. Knuckle wrinkles that stay as deep in a fist as in a flat hand look wrong.
8. **Nails too small, and flat.** Nail width and curve. A man's index nail is 12.3 mm wide on a finger 18.8 mm wide at the last joint, and it curves side to side with a radius of only 8.9 mm.
9. **Fur the same length all over an animal.** Guard hair length by area. Wolf: 25 to 30 mm on the forehead, 100 to 145 mm on the back, 120 to 150 mm in the mane. Brown bear in winter: 32 mm on the forehead, 90 mm on the rump.
10. **Hind legs built like human legs, with the heel near the ground.** Length of the bone between hock and toes. In a tall, narrow horse the hind cannon is 28.8 cm against a 35.0 cm thigh. The joint that points backward halfway up is the heel, not a knee.

## Not found, or only partly found

| what you asked for | what is missing | where the search went |
|---|---|---|
| chin width on the skin, by age | only bone width, all ages together | 3D face scan studies, chin CT studies |
| nose tip angle at 45 and 70 | true tip angle only for ages 18 to 35; a profile angle at the tip by age for women only | nose photo, scan and CT studies, including one CT ageing study |
| cheek fullness, both sexes by age | volume by age for women only; padding thickness from small groups | forensic face thickness studies from Greece, Nigeria, Iran, Saudi Arabia, Brazil, Korea, Azerbaijan |
| neck width and depth | not found with sex and age, so width is estimated | US worker and army surveys, neck studies |
| ear angle at 45 and 70 | only ages 18 to 19 have degrees | ear studies from eight countries |
| separate width of each finger bone | only joint and finger width | hand X-ray studies |
| men's ring finger bones, women's little finger tip bone | source table looks misprinted, so estimated | other hand X-ray studies |
| depth and layout of skin folds in a fist | only skin stretch and joint bend | skin strain and glove design studies |
| strand width by ancestry and area | only Thai adults by area | hair density studies from Thailand, India and the US |
| hair growth angle for each scalp area | no natural angles, only surgical cuts at the hairline | hair transplant studies |
| one full table of joint angles at 1.4 m/s | split over several studies near that speed | gait norm studies |
| spine angle while running | one study gives only the change per extra 1 m/s, with no base values | running studies at 3.3 to 5.6 m/s |
| arm angles at 3 m/s | not found | running studies |
| biggest knee and hip bend at 6 m/s | knee is a rough estimate, hip not found | running and sprint studies |
| spine and arm angles while sitting down and standing up | trunk lean for standing up only, nothing for the arms | chair rise studies |
| wolf forearm and paw bones, wolf leg bones by sex | not found | wolf bone papers; one data set needs a login |
| lion ear size and body coat length | not found | Mammalian Species account refused the visit; Heptner says only that the coat is short |
| bear ear length, and shoulder height for females | not found | Heptner, bear body size papers (their tables were not readable) |
| horse coat by body area, mane and tail hair length | only neck or whole body coat | coat length studies |
| golden eagle body feathers, standing height | not found; eagles have no outer ear to measure | feather atlas, feather guide, moult papers |

## How it was checked

- The CSV was read back with a parser: ten columns in every row, a number or a stated range, a unit and a link in every row, and no repeated rows.
- This file and the CSV are written from one list by the same script, so they hold the same values.
- Most values, including every one used in section 7, were read twice at the source.
- Values that contradicted themselves in the source were left out, and the table says so.
