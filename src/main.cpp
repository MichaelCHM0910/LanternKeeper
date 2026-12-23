#include "core/Game.h"
#include "scenes/GameScene.h"

#include <cstdlib>
#include <cstring>

// 中間那些 if 是命令列參數：--fresh 從新遊戲開始（錄影、測試用）、--stage N 直接進第 N 關、--autoshot 自動截圖測試。
int main(int argc, char** argv) {
    Game game;
    if (!game.init()) return 1;
    if (argc > 1 && std::strcmp(argv[1], "--autoshot") == 0) game.enableAutoShot(1);    // 開發用自動截圖
    if (argc > 1 && std::strcmp(argv[1], "--autoshot2") == 0) game.enableAutoShot(2);
    if (argc > 1 && std::strcmp(argv[1], "--autoshot3") == 0) game.enableAutoShot(3);    // 第 2、3 關
    if (argc > 1 && std::strcmp(argv[1], "--autoshot4") == 0) game.enableAutoShot(4);    // 小鎮
    if (argc > 1 && std::strcmp(argv[1], "--autoshot5") == 0) game.enableAutoShot(5);    // 從北邊查看告示板
    if (argc > 1 && std::strcmp(argv[1], "--autoshot6") == 0) game.enableAutoShot(6);    // 設定頁：無敵、加速
    if (argc > 1 && std::strcmp(argv[1], "--autoshot7") == 0) game.enableAutoShot(7);    // 難度、武器進化、特效
    // 錄影用：LanternKeeper.exe --fresh 從新遊戲開始，存到 save_record.txt（真正的 save.txt 不受影響）
    if (argc > 1 && std::strcmp(argv[1], "--fresh") == 0) game.useFreshSave("save_record.txt");
    // 測試用：LanternKeeper.exe --stage 2 直接從第 2 關開始
    if (argc > 2 && std::strcmp(argv[1], "--stage") == 0)
        game.scenes().request(std::make_unique<GameScene>(game, std::atoi(argv[2])));
    // 檢查鍵盤用：LanternKeeper.exe --keylog 會印出遊戲收到的每個按鍵
    if (argc > 1 && std::strcmp(argv[1], "--keylog") == 0) {
        game.enableKeyLog();
        game.useFreshSave("shots/save_keylog.txt");
    }
    game.run();
    return 0;
}
