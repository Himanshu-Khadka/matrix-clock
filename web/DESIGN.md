# Matrix clock page: design

**Audience:** one person with a phone, standing next to the clock, often sleepy. **Feel:** sturdy, plain, hands-on.

| Choice | Decision |
| --- | --- |
| Theme | calm-utility (mobile first, lists over cards) |
| Palette | workshop: moss green for actions, orange only for lit LEDs and ringing |
| Type | Manrope, three weights, served from the clock because its own Wi-Fi has no internet |
| Signature | the live 32x8 matrix on top; the timer's progress is a row of the same dots |
| Motion | CSS only, 120 to 200 ms, off when the phone asks for reduced motion |
| Effects budget | none |

**Resource list:** design-dna, Godly, DESIGN.md Library and Transitions.dev for reference only. GSAP, Lottie, Three.js,
react-three-fiber, shadergradient, liquid-glass-js, genjutsu, animos and Deck.gallery skipped: the whole page has to fit
in about 60 KB of the chip's flash and load without internet.

**Will not do:** gradients, glass, shadows on everything, icon circles, emoji, exclamation marks, all-caps labels.
