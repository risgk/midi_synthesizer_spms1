MIDI Synthesizer SPMS-1
=======================

- Spinel (Ruby AOT コンパイラ) で作った MIDI シンセサイザー
- 開発: ISGK Instruments (Ryo Ishigaki)
- <https://github.com/risgk/midi_synthesizer_spms1>
- [English README](./README.md) (英語版が正です)


SPMS-1 (type-2)
---------------

- Raspberry Pi Pico 2 用の、MIDI で操作するモノフォニック・セミモジュラー・シンセサイザー
- フィルタ: ZDF/TPT ステート・バリアブル・フィルタ (非線形リーク付き)、ローパス、バンドリジェクト、ハイパス、バンドパス出力
- コーラス (モノラルからステレオへ) とディレイ (ステレオ)、ステレオ出力
- 必要なハードウェア: Raspberry Pi Pico 2 と Pimoroni Pico Audio Pack (または代わりとなる I2S DAC ハードウェア)、または Raspberry Pi Pico 2 のみ (PWM Audio 出力、DAC 不要)
    - 写真: ブレッドボード上の Raspberry Pi Pico 2 からの PWM Audio を、各出力の RC ローパスフィルタを通して、ネジ端子付きの 3.5 mm ステレオジャックへ出力しています
- SPMS-1 Web: シンセサイザー本体が Web ブラウザで動きます (Web エディタ "spms1_editor.html" に組み込み)
- [README](./spms1_type2/README.ja.md)

![SPMS-1 (type-2), PWM Audio](./midi_synthesizer_spms1_type2_pwm_audio.jpg)


SPMS-1 (type-1) (Frozen)
------------------------

- M5Stack AtomS3 Lite と Raspberry Pi Pico 2 用のモノフォニック・セミモジュラー MIDI シンセサイザー
- フィルタ: ZDF/TPT ステート・バリアブル・フィルタ (遅延ソフトクリッピング付き)
- 必要なハードウェア: M5Stack AtomS3 Lite と Atomic Audio-3.5 Base (推奨)、または Raspberry Pi Pico 2 と Pimoroni Pico Audio Pack (または代わりとなる I2S DAC ハードウェア)
- [README](./spms1_type1/README.ja.md)

![SPMS-1 (type-1), AtomS3 Lite](./midi_synthesizer_spms1_type1_atoms3_lite.jpg)


SPMS-1 (type-0)
---------------

- 参照: [Spinel x Raspberry Pi Pico 2でシンセサイザーを作ってみた #nagoyark05 - Speaker Deck](https://speakerdeck.com/risgk/spinel-x-raspberry-pi-pico-2-de-shinsesaiza-o-tsuku-te-mita-nagoyark05)
- Raspberry Pi Pico 2 用のモノフォニック・セミモジュラー MIDI シンセサイザー
- フィルタ: 非線形バイカッド
- 必要なハードウェア: Raspberry Pi Pico 2、Pimoroni Pico Audio Pack (または代わりとなる I2S DAC ハードウェア)
- [README](./spms1_type0/README.ja.md)

![SPMS-1 (type-0), Pico Audio Pack](./midi_synthesizer_spms1_type0_pico_audio_pack.jpg)
