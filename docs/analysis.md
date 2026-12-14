# Measure a render

Run Python 3.10 or newer from the checkout. The tool uses only the standard library. It reads up to 4096 frames at a time.

```sh
python3 tools/audio_report.py tone.wav --tone 440 --gain 0.1 --block-size 512 --build "$(git rev-parse HEAD)" --json
```

Omit `--json` for text. Supply the renderer revision, linear gain, block size and optional integer `--seed` from the render log. Missing metadata stays unknown. The tool accepts ordinary mono and stereo RIFF PCM16 with one format chunk followed by one data chunk. It skips unknown chunks and rejects inconsistent lengths, partial frames and truncation.

Each PCM code is divided by 32768. DC is the mean. RMS includes DC. Levels in dBFS use 20 log10 of the linear value. Peak-to-peak is maximum minus minimum. Crest factor is peak divided by RMS. Zero crossings count sign changes across any zeros. Silence counts exact zero codes. Frame positions start at zero. A rail run counts consecutive samples at either PCM endpoint. A rail hit suggests possible clipping but cannot prove it. Stereo correlation uses centered samples.

For a target strictly between DC and Nyquist, the tool projects onto both sine and cosine and scales the magnitude by 2/N. Interpret it as sinusoid peak amplitude for whole cycles. Other frequencies can leak into this measurement. This is not a pitch detector.

Undefined values use JSON null or text n/a. Empty audio has counts of zero and no levels. Silence has zero RMS, undefined dBFS and no nonzero positions. Constant channels have undefined correlation.

The [fixture manifest](../tests/fixtures/pcm16.json) contains signed PCM codes at 48 kHz. The impulse has RMS 0.25. The cosine has amplitude 0.5 at 12 kHz. The CLI test separately renders a one-second 440 Hz sine with a peak of 0.1 and RMS near 0.07071.
