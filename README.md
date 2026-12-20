# Chromatic Drift

WAV の音響解析を使って映像を生成する openFrameworks アプリです。現在の Scene は Ribbons です。プレビューと MP4 書き出しで、同じ音響解析と Scene の実装を使います。

## 起動と書き出し

1. openFrameworks の `apps/myApps/mySketch` にある `mySketch.sln` を Visual Studio 2026 で開き、x64 の Release または Debug でビルドします。
2. Release は `bin\mySketch.exe`、Debug は `bin\mySketch_debug.exe` を起動します。`O` またはドラッグ＆ドロップで WAV を開きます。
3. MP4 を作る場合は `ffmpeg.exe` を PATH または `bin` に置きます。`E` で保存先を選び、`C` で中止できます。

コマンドラインではプロジェクトのルートから実行します。出力先には未使用のファイル名を指定します。

```powershell
.\bin\mySketch.exe --export ".\snd\Ofw-2026-0010.wav" ".\exports\take-01.mp4"
.\bin\mySketch.exe --export ".\snd\Ofw-2026-0010.wav" ".\exports\take-02.mp4" 1920 1080 30 --cpu
```

既定は 3840×2160、60 fps です。全キー操作、入力形式、Ribbons の楽曲別設定は [EXPORT.md](EXPORT.md) を参照してください。

## 構成

| 場所 | 役割 |
| --- | --- |
| `src/main.cpp` | コマンドライン引数、OpenGL ウィンドウ、コンソールの中止要求 |
| `src/ofApp.*` | ファイル選択、再生状態、キー、HUD、Scene 選択、書き出しの開始と終了 |
| `src/audio/` | `PcmWave` と `AudioView` による PCM の保持と参照、`PcmPlayer` による再生、`AudioAnalyzer` による解析、`AudioFeatures` による結果の共有 |
| `src/common/` | `SceneControls` による強度、シード、残像時間の受け渡し |
| `src/scenes/` | `IScene` と更新時の引数 `SceneStep`、Ribbons の演出、形状、色、残像、描画 |
| `src/rendering/` | `SceneRenderer` による解析と Scene 更新の進行、`OfflineExport` によるフレーム管理、FBO、FFmpeg 連携 |
| `snd/` | 入力 WAV と任意の楽曲別演出データ。Ribbons は WAV と同名の `.motion.json` を読みます |

### データの流れ

| 経路 | 入力と時刻 | 共通処理後の出力 |
| --- | --- | --- |
| プレビュー | `PcmPlayer` が保持する PCM と XAudio2 の再生位置 | ウィンドウに描画し、`ofApp` が HUD を重ねる |
| 書き出し | `PcmWave` が保持する PCM とフレーム番号から求めたサンプル位置 | FBO から読み出した映像と元の WAV を FFmpeg で MP4 にまとめる |

両方の経路で `SceneRenderer` が PCM の参照 `AudioView` とサンプル位置を受け取ります。`AudioAnalyzer` が解析した `AudioFeatures` を `IScene` に渡し、状態を更新してから描画します。

各 `SceneRenderer` は専用の Scene、解析器、直前のサンプル位置を持ちます。書き出し開始時に設定をコピーし、プレビューを一時停止して別のインスタンスで先頭から処理します。終了時は元のプレビューに戻ります。

サンプル位置はチャンネルをまとめた PCM フレーム単位です。出力フレーム `n` の時刻は `n / fps` 秒、解析位置は `floor(n × sampleRate / fps)` です。48 kHz・60 fps の場合は 800 サンプルずつ進みます。FFT は 1024 点で、隣り合う解析位置の間隔を最大 256 サンプルに分割します。プレビューのみ、処理が遅れたときに最大 12 ホップまで追いつき処理を行います。

`OfflineExport` は GL スレッドで FBO を読み出し、2 枚の RGBA バッファを交互に使って前のフレームを非同期で FFmpeg に送ります。H.264 は NVENC の利用可否を事前に確認し、使用できない場合や `--cpu` 指定時は libx264 を使います。音声は元 WAV から ALAC に変換します。正常終了時に一時ファイルを指定した MP4 名に変更します。

## 新しい Scene を追加する

1. `src/scenes/` にヘッダーと実装を作り、[IScene.h](src/scenes/IScene.h) の `IScene` を継承します。Visual Studio の `src\scenes` フィルターに両方のファイルを追加し、プロジェクトとフィルターを保存します。
2. 下表のメソッドを実装します。Scene 固有のパラメーター、メッシュ、`ofShader`、履歴はそのインスタンスのメンバーに持たせます。シェーダーのファイルは例えば `bin/data/shaders/MyScene/` に分けて配置できます。
3. `ofApp.cpp` にヘッダーを追加し、`ofApp::createScene` で楽曲に応じて新しいインスタンスを返します。ここは GUI とコマンドラインの共通の選択箇所です。起動直後の空パスにも対応します。以下は `MyScene` を実装した場合の例です。

```cpp
std::unique_ptr<IScene> ofApp::createScene(const fs::path& track) const {
    if (track.stem() == L"MyTrack") {
        return std::make_unique<MyScene>();
    }
    return std::make_unique<Ribbons>();
}
```

| メソッド | タイミングと用途 |
| --- | --- |
| `loadTrack(path)` | WAV が指定された場合に初期化時に 1 回。必要な楽曲別ファイルを読み込みます。省略可能です。 |
| `reset(controls)` | 初期化、先頭からの再生、ループで呼ばれます。演出設定を保持し、シード、シミュレーション、残像を初期化します。 |
| `update(step)` | 解析の各ステップで呼ばれます。`step.dt` 秒だけ動きを進めます。1 描画につき 0 回から複数回です。 |
| `endFrame(frame)` | サンプル位置 0 を含めて毎フレーム 1 回。`frame.dt` は描画間隔です。メッシュ生成や残像の記録に使えます。省略可能です。 |
| `draw(width, height)` | 指定された描画先の寸法で背景と映像を描きます。GL の状態は描画後に戻します。 |
| `drive()` | 進捗ログに出す実効強度を返します。省略時は 1.0 です。 |

`SceneStep` の `audio` と `controls` は呼び出し中だけ参照し、必要な値は Scene にコピーします。`seconds` と `remaining` は楽曲の経過秒数と残り秒数です。未再生時や一時停止時は `idle` が真になり、両方とも 0 です。Scene の時刻は渡された値を使います。実時間やウィンドウ寸法に依存するとオフライン出力の動きが変わります。

[AudioFeatures](src/audio/AudioFeatures.h) から 512 ビンの `spectrum`、ビン幅 `hzPerBin`、低域から高域の 4 帯域の `energy`、`spectralFlux` を取得できます。瞬間的な `transient` と `kickOnset` は `update` で拾います。`hitStrength`、`kick`、`kickActivity` は減衰を含む値です。サンプル 0 では最初の解析結果を `endFrame` で受け取れます。

追加後は同じ WAV をプレビューと短い書き出しで確認します。音声処理と `OfflineExport` はそのまま再利用できます。将来、全 Scene に共通のポストプロセスを追加する場合の挿入箇所は `SceneRenderer::draw` です。HUD の合成と FBO の読み出しはその後に行われます。
