# 燈火守夜人 Lantern Keeper

C++17 + Allegro 5 製作的俯視角生存動作遊戲。

## 編譯與執行

開發環境：Windows 11、MSYS2 UCRT64、g++ 16.2、Allegro 5.2。

**1. 安裝套件**（在「MSYS2 UCRT64」終端機，只要做一次）

```bash
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-make mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-allegro
```

**2. 編譯並執行**（在「MSYS2 UCRT64」終端機，先 `cd` 到這個資料夾）

```bash
mingw32-make -j8      # 編譯 → LanternKeeper.exe（從頭編譯約 15 秒；不加 -j8 約 75 秒）
mingw32-make run      # 編譯並執行
mingw32-make test     # 不開視窗的邏輯測試（BFS 流場、出怪檔、冷卻、抽卡、存檔、對話檔）
mingw32-make clean    # 清除，之後可以重新編譯
```

有裝 `make` 的話，把 `mingw32-make` 換成 `make` 也一樣。用 Git Bash 的話，先執行 `export PATH=/c/msys64/ucrt64/bin:$PATH`。

**用 VS Code**：用「開啟資料夾」打開這個資料夾，按 `Ctrl+Shift+B` 會從頭重新編譯，成功後直接以新存檔開啟遊戲（設定在 `.vscode/tasks.json`，MSYS2 裝在別的位置要改裡面的 PATH）。

編譯好之後，也可以在檔案總管雙擊 `play.bat` 執行（它會把 `C:\msys64\ucrt64\bin` 的 DLL 加進 PATH；MSYS2 裝在別的位置要改這一行）。

> `Game.cpp` 指定用 OpenGL 建立視窗，因為 Allegro 預設的 Direct3D 在部分電腦上會在開視窗時當掉。

## 操作

| 按鍵 | 功能 |
|---|---|
| W A S D / 方向鍵 | 移動（武器自動攻擊） |
| Space | 衝刺（途中無敵，冷卻 2 秒） |
| Q | 燈火爆發（能量滿才能用） |
| E | 小鎮裡和 NPC 說話、看告示板；劇情對話時跳下一句 |
| 1 2 3 / 滑鼠 | 升級時選卡片 |
| ← → / 滑鼠 | 告示板切換難度 |
| ESC | 暫停（繼續、音量、重新開始、回小鎮、回主選單）；對話時略過 |
| F11 | 切換全螢幕（設定畫面也可以切） |

### 難度

在小鎮的告示板用 ← → 切換，會記在 `settings.txt`；每一夜通過過的最高難度會顯示在告示板上。倍率表在 `src/logic/Difficulty.h`：

| 難度 | 敵人血量 | 小怪速度 | 受到的傷害 | 小怪數量 | 金幣 |
|---|---|---|---|---|---|
| 輕鬆 | ×0.75 | ×1 | ×0.6 | ×0.9 | ×0.8 |
| 普通 | ×1 | ×1 | ×1 | ×1 | ×1 |
| 惡夢 | ×1.5 | ×1.12 | ×1.5 | ×1.3 | ×2 |

### 武器進化

武器升到 Lv5，而且拿過指定的被動（1 級就夠），下次升級時第一張一定是進化卡：

| 武器 | 需要的被動 | 進化後 |
|---|---|---|
| 燈火彈 | 明亮燈芯 | 鳳凰火：打中後爆炸，燒傷周圍 |
| 旋轉燈籠 | 輕快步伐 | 走馬燈：內外兩圈反方向旋轉 |
| 符咒 | 引魂之手 | 五雷符：自動瞄準最近的敵人，打中後連鎖閃電，最多再跳 3 隻 |
| 火焰環 | 強健體魄 | 紅蓮業火：連續兩圈，每次回復 3 HP |

所有武器都有 10% 機率爆擊，傷害 1.8 倍。

### 無敵、加速

主選單 → 設定（或關卡中 ESC → 設定），用 ← → 切換，會記在 `settings.txt`：

- **無敵**：不會受傷（時間到仍然會失敗）。
- **遊戲加速**：×1、×1.5、×2。做法是一幀多跑幾次 `update()`，每次的 `dt` 不變。

### 除錯鍵（錄影、測試用）

F1 顯示說明、F2 顯示 BFS 流場步數、F3 立即升級、F4 點亮全部燈籠（叫出 Boss）、F5 能量集滿、F6 無敵、F7 時間快轉 60 秒、F8 直接過關（測試第 2、3 關與結局用）、F9 切換加速。除錯鍵只在關卡中有效。

## 遊戲流程與存檔

主選單 Start → 小鎮（第一次會播開場劇情）→ 告示板選關（第一次出發前有一小段劇情）→ 關卡 → 結算 → 回小鎮（播關卡後劇情、解鎖下一夜）；
第 3 夜過關後是結局（結局對話 + 黎明）。關卡中倒下 → Game Over，可以重新開始或回小鎮。

- 小鎮 NPC：村長婆婆（交代任務、推進劇情）、鐵匠阿鋼（鐵匠鋪）、告示板（選擇已解鎖的關卡）。頭上的 `!` 表示有新的事情，`$` 表示有買得起的東西。
- 鐵匠鋪永久強化：厚實斗篷（初始 HP +15）、精鍛燈芯（攻擊 +8%）、輕便草鞋（移速 +5%）、磁石護符（拾取 +20%）各 5 級，不滅燈油（每關復活 1 次）1 級；價格 = 基本價 ×（目前等級 + 1）。
- 金幣：過關或倒下時，這一關撿到的金幣都會帶回小鎮；從暫停選單中途離開則不會。
- 存檔是執行檔旁邊的 `save.txt`（純文字：金幣、已通過關卡、每一夜的最高難度、強化等級、看過的劇情）。設定畫面可以「重置存檔」（按兩次確認）。
- 劇情文字在 `assets/story/dialogue.txt`（`[段落]` + `說話者|台詞`），改劇情不用重新編譯。

## 資料夾

```
src/core/      Game 主迴圈、SceneManager、RAII 資源、Input、Audio、Sprites（圖片替換）、Cooldown、Camera
src/logic/     不依賴 Allegro 的邏輯：FlowField（BFS）、WaveScript（出怪檔）、抽卡、升級表、SaveData（存檔＋鐵匠鋪價格）、Dialogue（劇情檔）
src/world/     Level（擁有所有物件、碰撞、生成／移除）、TileMap、光照、特效
src/entities/  Entity 基底 → Player、Enemy（+ MoveStrategy）、Gravekeeper（Boss FSM）、Projectile、Pickup、Lantern
src/weapons/   Weapon 基底 → 燈火彈、旋轉燈籠、符咒、火焰環
src/scenes/    標題、主選單、設定、說明、小鎮、關卡、Game Over、結算、結局
src/town/      Npc 基底 → 村長婆婆、鐵匠、告示板（按 E 時各自決定要做什麼）
src/ui/        HUD、升級卡片、選單、對話框＋立繪、繪圖小工具
assets/maps/   地圖文字檔（. 草地 , 路 # 樹 T 墓碑 L 燈籠 P 出生點）
assets/waves/  出怪檔（時間 種類 數量 間隔）
assets/story/  劇情對話檔
assets/audio/  音樂與音效（tools/gen_audio.py 產生；找不到檔案會靜音略過）
assets/images/ 像素圖（tools/gen_sprites.py 產生；有圖就用圖，沒有就用程式畫的）；_templates/ 是 Piskel 空白範本
assets/fonts/  字型（放 NotoSansTC-Regular.ttf；沒有的話暫時用微軟正黑體）
tests/         make test 的測試
```

## 素材來源與授權

> 遊戲本身只有 C++。下面提到的 `tools/*.py` 是製作素材用的輔助腳本，執行遊戲用不到，所以沒有放進來。

- **音樂、音效**：全部由 `tools/gen_audio.py` 用程式合成（方波、三角波、雜訊 + ADSR 包絡線），旋律自己寫，
  沒有使用任何外部素材。要改旋律就改腳本裡的音符字串，再執行 `python tools/gen_audio.py`（需要 numpy）。
- **圖片**：`assets/images/` 的像素圖全部由 `tools/gen_sprites.py` 用程式一格一格點出來（自製，沒有外部素材）；
  PNG 可以匯入 Piskel 修改。刪掉某張圖，遊戲就改回用 Allegro primitives 畫那個角色。
- **字型**：目前用 Windows 內建的微軟正黑體（`assets/fonts/` 還沒放字型檔）。之後若下載 Noto Sans TC（SIL Open Font License）要在這裡註明。

## 圖片替換（Piskel）

`assets/images/<名字>.png` 存在就畫圖，不存在就用程式畫的 → 可以畫好一張換一張。
重新產生全部的圖：`python tools/gen_sprites.py`（只產生一類：`python tools/gen_sprites.py bosses`；類別有 player、tiles、minions、bosses、npcs、portraits）。
**用 Piskel 手改過的圖，不要再跑 gen_sprites.py**（會被蓋掉），或先改腳本裡對應的函式。
`python tools/make_sprite_templates.py` 會在 `assets/images/_templates/` 產生每張圖的空白範本（格線、腳底位置），
在 Piskel 用 Import 匯入範本照著畫，完成後 Export → PNG（Spritesheet，欄數照下表）存成 `assets/images/<名字>.png`。

規則：每一格都是正方形；**橫向 = 動畫格**（格數自動用圖寬 ÷ 格高算），**縱向 = 列**（列數固定，見下表）。

| 檔名 | 建議每格 | 列 | 每列格數 | 列的意思 |
|------|---------|----|---------|---------|
| player | 24 | 4 | 4 | 下、左、右、上（停下來時用第 1 格） |
| wisp / bat / thief / minebug | 16 | 1 | 4 | 動畫（面向左時自動翻轉） |
| elite / archer | 24 | 1 | 4 | 動畫 |
| gravekeeper | 64 | 2 | 4 | 第一階段、第二階段 |
| bamboo_demon | 64 | 2 | 4 | 平常、旋轉衝撞 |
| lava_golem | 72 | 3 | 4 | 第一、二、三（狂暴）階段 |
| npc_granny | 24 | 1 | 2 | 站著 |
| npc_smith | 24 | 1 | 4 | 打鐵（一次敲打的 4 格） |
| npc_farmer、npc_girl | 24 | 1 | 4 | 村民阿福伯、小蓮走路 |
| portrait_keeper / portrait_granny / portrait_smith | 80 | 1 | 2 | 閉嘴、張嘴（說話時切換） |
| tiles_town / tiles_graveyard / tiles_bamboo / tiles_mine | 16 | 1 | 最多 9 | 地圖圖塊，由左到右：地面 `.`、路 `,`、樹／竹／岩壁 `#`、障礙物 `T`、池塘 `W`、柵欄 `f`、地基 `H`、落石區 `r`、岩漿 `V` |

圖塊可以只畫前幾格（例如只畫地面、路、樹三格，圖寬 96），後面的種類照舊用程式畫；但中間不能跳過。
遊戲裡固定放大成整數倍（角色、圖塊 2 倍，立繪 4 倍），所以照「建議每格」的大小畫最清楚；不同大小也能用，只是放大倍數不是整數。
影子、發光、預警線、血條還是程式畫的，不用畫在圖裡。大小或位置要調整：搜尋 `sprite::draw("名字"`。

## 開發用

`LanternKeeper.exe --autoshot`、`--autoshot2`、`--autoshot3`（第 2、3 關＋結局）、`--autoshot4`（小鎮、鐵匠鋪、告示板、回小鎮）、`--autoshot5`（告示板）、`--autoshot6`（設定頁的無敵、加速）、`--autoshot7`（難度選項、四種武器進化、大招）：
自動照腳本操作並截圖到 `shots/`（檢查畫面用，不是遊戲功能；用的是 `shots/save_autoshot.txt`，不會動到真正的 `save.txt`）。
`LanternKeeper.exe --stage 2`：直接從第 2 關開始（測試用）。
雙擊 `play.bat` = 一般遊玩（用 `save.txt`）。音量、全螢幕、畫面震動存在 `settings.txt`（暫停選單 → 設定）。`LanternKeeper.exe --fresh`（或雙擊 `record.bat`）：從新遊戲開始，存到 `save_record.txt`，錄影、測試用，不會動到 `save.txt`。地圖產生器在 `tools/genmap_stage*.py`、`tools/genmap_town.py`。
