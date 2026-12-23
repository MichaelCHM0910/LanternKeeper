#pragma once
// 關卡中的介面。版面原則：
//   上方整條：經驗條（升級進度一眼看到）
//   左上：血條（最重要，放在視線最先看的位置）＋武器等級
//   上方中央：夜晚倒數、燈籠進度；右上：金幣、擊倒數
//   左下：兩個技能鈕（衝刺 Space、燈火爆發 Q），冷卻／充能用圓環表示
//   下方中央：Boss 血條（受到的傷害會先變白再慢慢縮短）
//   血量低於 30% 時畫面四周泛紅
class Game;
class Level;

class Hud {
public:
    void draw(Game& game, const Level& level);

private:
    float bossTrail_ = 1.0f;   // Boss 血條的「白色殘影」比例
    double lastTime_ = 0.0;
};
