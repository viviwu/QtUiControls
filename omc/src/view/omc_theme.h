/**
* @file
* @brief OmcTheme：典雅白 / 时尚黑双主题、跟随系统配色与整体样式表
* @author wuxw
*/

#pragma once

#include <QString>
#include <functional>

class QApplication;
class QMenu;
class QWidget;

namespace OmcTheme {

/// 主题模式：跟随系统 / 典雅白 / 时尚黑
enum class Mode { System, Light, Dark };

/// 实际生效的配色（System 根据系统外观解析为 Light 或 Dark）
enum class Palette { Light, Dark };

/// 主题配色方案（中性与品牌色项；明暗主题各自提供一套）
struct Scheme {
    QString bg;                 // 页面底色
    QString surface;            // 卡片 / 侧栏 / 顶栏 / 表体
    QString surfaceAlt;         // 输入框 / 次级控件 / 只读底
    QString surfaceSoft;        // 表头 / 角标
    QString surfaceRowAlt;      // 斑马纹 / 次级行卡片
    QString surfaceHover;       // 悬停底色
    QString navHover;           // 导航项悬停
    QString tabIdle;            // 未选中标签
    QString border;             // 卡片边框
    QString borderSoft;         // 控件柔和边框
    QString borderSubtle;       // 更浅的分隔线
    QString borderDisabled;     // 禁用态边框
    QString borderControl;      // 表单控件边框
    QString scrollHandle;       // 滚动条滑块
    QString scrollHandleHover;  // 滚动条滑块悬停 / 悬停边框
    QString text;               // 主标题文字
    QString textBody;           // 正文文字
    QString textSecondary;      // 次级文字
    QString textMuted;          // 说明文字
    QString textFaint;          // 弱提示文字
    QString toastBg;            // Toast 背景
    QString tableSelBg;         // 表格选中底色
    QString tableSelText;       // 表格选中文字
    QString onBrand;            // 品牌彩色上的文字（两套一致）
    QString brand;              // 品牌橙（Logo / 渐变 / 强调）
    QString brandPrimary;       // 主按钮底色（白字可读）
    QString brandPrimaryHover;  // 主按钮悬停
    QString brandPrimaryPressed;// 主按钮按下
    QString brandDisabled;      // 主按钮禁用
    QString brandText;          // 品牌色文字 / 链接 / 选中态
    QString brandTextHover;     // 品牌色文字悬停
    QString brandSoft;          // 品牌浅底（导航选中 / 标签 / 软按钮）
    QString brandSoftHover;     // 品牌浅底悬停
    QString brandBorder;        // 品牌浅底边框 / 悬停边框
    QString brandSelection;     // 输入框文字选区
    QString onBrandMuted;       // 品牌色大底上的次级文字
    QString brandGradientStart; // 品牌渐变深色端
    QString brandGradientMid;   // 品牌渐变中间色
    QString brandGradientLight; // 品牌渐变亮色端
};

Mode mode();
/// 切换主题；persist=false 仅本次运行生效（用于 --theme 命令行覆盖）
void setMode(Mode mode, bool persist = true);
QString modeKey(Mode mode);
QString modeLabel(Mode mode);
Mode modeFromKey(const QString &key, bool *ok = nullptr);

Palette effectivePalette();
bool isDark();
const Scheme &scheme(Palette palette = effectivePalette());
QString color(const QString &name, Palette palette = effectivePalette());

/// 将 QSS 模板中的 {{占位符}} 展开为指定配色的实际色值
QString applyScheme(const QString &qssTemplate, Palette palette);
QString omcStyleSheet(Palette palette = effectivePalette());

/// 应用主题到 QApplication（QSS + QPalette），并监听系统配色变化
void apply(QApplication *app = nullptr);

/// 主题按钮文案（典雅白 / 时尚黑 / 跟随系统）
QString themeButtonLabel();
/// 创建「典雅白 / 时尚黑 / 跟随系统」三选项菜单；onChanged 在切换后回调
QMenu *createThemeMenu(QWidget *parent, const std::function<void()> &onChanged = {});

} // namespace OmcTheme

/// 兼容旧调用：按当前模式返回主窗口样式表
QString omcStyleSheet();
