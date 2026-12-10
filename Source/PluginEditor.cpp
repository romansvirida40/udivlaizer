// UDIVLAIZER — editor implementation.
#include "PluginEditor.h"

using namespace udv;

namespace
{
    constexpr int kW = 1200, kH = 720;
    const juce::Rectangle<int> kRvPanel   { 0, 54, 300, 586 };
    const juce::Rectangle<int> kDlPanel   { 900, 54, 300, 586 };
    const juce::Rectangle<int> kCentre    { 300, 54, 600, 586 };
    const juce::Rectangle<int> kBottom    { 0, 640, 1200, 80 };

    struct KnobDef { const char* id; const char* label; const char* tip; bool bipolar; };

    const KnobDef kReverbHero[] = {
        { ids::rvMix,       "Mix",        "Баланс сухого и обработанного сигнала реверберации.", false },
        { ids::rvDecay,     "Decay",      "Время затухания хвоста (RT60), 0.1 – 70 с. Определяет, как долго видны световые следы отражений в доме.", false },
        { ids::rvSize,      "Size",       "Размер пространства. Площадь дома растёт линейно с этой ручкой (каждый % добавляет одинаковую площадь).", false },
    };
    const KnobDef kReverbSmall[] = {
        { ids::rvPredelay,  "Predelay",   "Задержка перед началом реверберации, 0 – 500 мс.", false },
        { ids::rvAttack,    "Attack",     "Нарастание реверберации: от мгновенного удара до плавного набухания. В Nonlin — форма гейта.", false },
        { ids::rvEarly,     "Early Diff", "Плотность входной диффузии.", false },
        { ids::rvLate,      "Late Diff",  "Плотность хвоста.", false },
        { ids::rvModRate,   "Mod Rate",   "Скорость модуляции хвоста.", false },
        { ids::rvModDepth,  "Mod Depth",  "Глубина модуляции хвоста. Тип модуляции зависит от алгоритма.", false },
        { ids::rvLowCut,    "Low Cut",    "Срез низов на входе реверберации.", false },
        { ids::rvHighCut,   "High Cut",   "Срез верхов на входе реверберации.", false },
        { ids::rvPan,       "Pan",        "Панорама хвоста: увести реверберацию в левое или правое ухо (стерео сворачивается к одной стороне, ничего не теряется).", true },
        { ids::rvWidth,     "Width",      "Стереоширина реверберации.", false },
        { ids::rvDuck,      "Duck",       "Дакер: хвост приглушается, пока играет входной сигнал, и раскрывается в паузах. Окна дома тускнеют вместе с ним.", false },
        { ids::rvGate,      "Gate",       "Авто-гейт: хвост обрывается через заданное время после того, как вход затих (Off — выключен).", false },
    };
    const KnobDef kDelayHero[] = {
        { ids::dlTime,      "Time",       "Время задержки в мс (1 – 5000). При SYNC время задаёт деление такта. Задаёт расстояние между фантомными домами.", false },
        { ids::dlFeedback,  "Feedback",   "Обратная связь. Выше 100 % — контролируемое самовозбуждение. Задаёт, сколько фантомов видно.", false },
        { ids::dlMix,       "Mix",        "Баланс сухого сигнала и эха. Задаёт яркость фантомов.", false },
    };
    const KnobDef kDelaySmall[] = {
        { ids::dlGroove,    "Groove",     "Shuffle / swing: каждое второе эхо запаздывает. 50 % ≈ триольный свинг, 100 % = 3:1. Стили Single, Dual, Ratio, Ping Pong.", false },
        { ids::dlFeel,      "Feel",       "Rush / Drag: эхо спешит (влево) или тянется за битом (вправо), ±10 %.", true },
        { ids::dlAccent,    "Accent",     "Баланс громкости эхо на сильную и слабую долю.", true },
        { ids::dlDrive,     "Drive",      "Насыщение внутри петли (ADAA, без алиасинга). Характер зависит от режима.", false },
        { ids::dlWidth,     "Width",      "Стереоширина эха (M/S), 0 – 200 %.", false },
        { ids::dlSpread,    "Spread",     "Разнос времени L/R; в Rhythm — ширина панорамы головок.", true },
        { ids::dlAge,       "Age",        "Износ: потеря верхов, шум, нестабильность скорости. В LoFi — понижение частоты дискретизации.", false },
        { ids::dlPan,       "Pan",        "Панорама эха: отдельно от реверберации — например, эхо слева, хвост справа.", true },
        { ids::dlDiffAmt,   "Diffusion",  "Размывает повторы: от чётких эхо до плотной текстуры.", false },
        { ids::dlPitch,     "Pitch",      "Сдвиг высоты тона внутри обратной связи. Режимы Pitch, Ghost, Reverse Pitch, PitchDuck.", true },
        { ids::dlLowCut,    "Low Cut",    "Фильтр низов в петле обратной связи.", false },
        { ids::dlHighCut,   "High Cut",   "Фильтр верхов в петле обратной связи.", false },
    };

    void placeGrid (std::vector<std::unique_ptr<Knob>>& knobs, juce::Rectangle<int> area, int cols, int rowH)
    {
        const int cw = area.getWidth() / cols;
        for (size_t i = 0; i < knobs.size(); ++i)
        {
            const int c = (int) i % cols, r = (int) i / cols;
            knobs[i]->setBounds (area.getX() + c * cw, area.getY() + r * rowH, cw, rowH - 4);
        }
    }
}

//==============================================================================
// Advanced panel
//==============================================================================
AdvancedPanel::AdvancedPanel (UdivlaizerProcessor& p) : proc (p)
{
    auto& s = p.apvts;
    auto addKnob = [&] (int page, const juce::String& id, const juce::String& label, const juce::String& tip, bool bip = false) -> Knob*
    {
        auto k = std::make_unique<Knob> (s, id, label, tip, bip, page == 0 || page == 3 || page == 5 ? KnobKind::SmallReverb : KnobKind::SmallDelay);
        auto* raw = k.get();
        addChildComponent (*k);
        pages[page].push_back (std::move (k));
        return raw;
    };

    // REVERB
    addKnob (0, ids::rvBassMult,  "Bass Mult",  ru ("Множитель времени затухания низких частот (ниже Bass X-over)."));
    addKnob (0, ids::rvBassXover, "Bass X-over",ru ("Частота раздела низов для Bass Mult."));
    addKnob (0, ids::rvHfDamp,    "HF Damping", ru ("Дополнительное поглощение верхов в каждом проходе петли."));
    addKnob (0, ids::rvHighShelf, "High Shelf", ru ("Ускорение затухания высоких частот."));
    addKnob (0, ids::rvHighFreq,  "High Freq",  ru ("Частота, выше которой действует High Shelf."));
    addKnob (0, ids::rvWidth,     "Width",      ru ("Стереоширина реверберации, 0 – 200 %."));
    addKnob (0, ids::rvModRate,   "Mod Rate",   ru ("Скорость модуляции хвоста."));
    addKnob (0, ids::rvModDepth,  "Mod Depth",  ru ("Глубина модуляции хвоста."));
    addKnob (0, ids::rvErLevel,   "Early Level",ru ("Уровень ранних отражений относительно хвоста."));
    addKnob (0, ids::rvEarly,     "Early Diff", ru ("Входная диффузия."));
    addKnob (0, ids::rvLate,      "Late Diff",  ru ("Диффузия хвоста."));
    addKnob (0, ids::rvDuckRel,   "Duck Rel",   ru ("Скорость, с которой хвост раскрывается после дакинга."));

    // DELAY
    addKnob (1, ids::dlEra,       "Era",        ru ("Эпоха/технология: состав ленты, число ступеней BBD, разрядность Digital/LoFi, размер зерна Pitch, частота Clarity."));
    addKnob (1, ids::dlFlutter,   "Flutter",    ru ("Быстрая модуляция скорости (дрожание ленты)."));
    addKnob (1, ids::dlWow,       "Wow",        ru ("Медленная модуляция скорости."));
    addKnob (1, ids::dlDiffAmt,   "Diffusion",  ru ("Размытие повторов."));
    addKnob (1, ids::dlDiffSize,  "Diff Size",  ru ("Размер диффузоров: от зернистой до протяжённой размытости."));
    detuneKnob = addKnob (1, ids::dlDetune, "Detune", ru ("Расстройка двух питч-голосов в центах (Pitch / Ghost / Reverse / PitchDuck)."));
    addKnob (1, ids::dlCrossfeed, "Crossfeed",  ru ("Перекрёстная стереообратная связь между линиями."));
    duckKnob = addKnob (1, ids::dlDuck, "Duck", ru ("Глубина дакинга эха входным сигналом (режимы BBD Duck, DuckTape, PitchDuck, Clarity)."));
    duckRelKnob = addKnob (1, ids::dlDuckRel, "Duck Release", ru ("Время восстановления эха после дакинга."));
    addKnob (1, ids::dlFeedback,  "Feedback",   ru ("Обратная связь, 0 – 120 %."));
    addKnob (1, ids::dlLowCut,    "Low Cut",    ru ("Фильтр низов в петле."));
    addKnob (1, ids::dlHighCut,   "High Cut",   ru ("Фильтр верхов в петле."));
    ratioCombo = std::make_unique<ParamCombo> (s, ids::dlRatio, ru ("Отношение времени правого канала к левому (стиль Ratio)."));
    addChildComponent (*ratioCombo);
    ratioLabel.setText ("RATIO", juce::dontSendNotification);
    ratioLabel.setFont (theme::caps (9.5f, 0.1f));
    ratioLabel.setColour (juce::Label::textColourId, theme::textDim);
    addChildComponent (ratioLabel);

    // TAPS
    for (int i = 0; i < 4; ++i)
    {
        auto t = std::make_unique<ParamToggle> (s, ids::tapOn (i), "TAP " + juce::String (i + 1), ru ("Включить / выключить тап ") + juce::String (i + 1) + ru (" (стиль Quad)."));
        tapComponents.push_back (t.get());
        addChildComponent (*t);
        pages[2].push_back (std::move (t));
        tapComponents.push_back (addKnob (2, ids::tapRatio (i), "Time", ru ("Время тапа как доля от Delay Time.")));
        tapComponents.push_back (addKnob (2, ids::tapLevel (i), "Level", ru ("Громкость тапа.")));
        tapComponents.push_back (addKnob (2, ids::tapPan (i), "Pan", ru ("Панорама тапа."), true));
    }

    // GLOBAL
    {
        auto seg = std::make_unique<SegmentedChoice> (s, ids::routing, routingNames());
        seg->setTooltip (ru ("Маршрутизация движков: параллельно или последовательно."));
        addChildComponent (*seg);
        pages[3].push_back (std::move (seg));
        addKnob (3, ids::outGain, "Output", ru ("Общий выходной уровень."));
        auto lim = std::make_unique<ParamToggle> (s, ids::limiter, "LIMITER", ru ("Мягкий защитный лимитер на выходе (потолок 0 dBFS)."));
        addChildComponent (*lim);
        pages[3].push_back (std::move (lim));
        addKnob (3, ids::bleed, "Bleed", ru ("Перекрёстная связь движков: эхо подаётся в реверберацию, хвост — обратно в Delay. С авто-контролем уровня."));
    }

    // RHYTHM (EchoBoy-style rhythm echo + groove)
    {
        auto pat = std::make_unique<ParamCombo> (s, ids::dlRhythm, ru ("Ритм-паттерн: позиции до 16 «головок» на такте из 16 шагов (шаг = Delay Time)."));
        rhythmCombo = pat.get();
        addChildComponent (*pat);
        pages[4].push_back (std::move (pat));
        rhythmKnobs.push_back (addKnob (4, ids::dlRepeats, "Repeats", ru ("Сколько головок паттерна звучит (1 – 16).")));
        rhythmKnobs.push_back (addKnob (4, ids::dlShape, "Shape", ru ("Кривая громкости головок: затухание ← ровно → нарастание."), true));
        grooveKnobs.push_back (addKnob (4, ids::dlGroove, "Groove", ru ("Shuffle / swing каждого второго эха.")));
        addKnob (4, ids::dlFeel, "Feel", ru ("Rush / Drag, ±10 %."), true);
        grooveKnobs.push_back (addKnob (4, ids::dlAccent, "Accent", ru ("Баланс сильных и слабых эхо."), true));
        auto pr = std::make_unique<ParamToggle> (s, ids::dlPrime, "PRIME", ru ("Prime Numbers: длины задержек округляются до разных простых чисел сэмплов — повторы не складываются в резонанс."));
        addChildComponent (*pr);
        pages[4].push_back (std::move (pr));
    }

    // EQ / SPACE (reverb colour EQ + placement)
    {
        auto eq = std::make_unique<EqCurveEditor> (p);
        addChildComponent (*eq);
        pages[5].push_back (std::move (eq));
        auto mode = std::make_unique<SegmentedChoice> (s, ids::rvEqMode, juce::StringArray { "STEREO", "MID", "SIDE" }, theme::rvHot1);
        mode->setTooltip (ru ("Где работает EQ: на всём хвосте (Stereo), только в центре (Mid) или только по краям (Side). Например, срезать низ только у Side — хвост станет шире и чище."));
        addChildComponent (*mode);
        pages[5].push_back (std::move (mode));
        addKnob (5, ids::rvEqLowF,  "Low Freq",  ru ("Частота низкой полки EQ хвоста."));
        addKnob (5, ids::rvEqLowG,  "Low Gain",  ru ("Усиление / ослабление низов хвоста, ±12 дБ."), true);
        addKnob (5, ids::rvEqMidF,  "Mid Freq",  ru ("Частота колокола EQ хвоста."));
        addKnob (5, ids::rvEqMidG,  "Mid Gain",  ru ("Колокол: убрать «бубнёж» или добавить тела, ±12 дБ."), true);
        addKnob (5, ids::rvEqHighF, "High Freq", ru ("Частота высокой полки EQ хвоста."));
        addKnob (5, ids::rvEqHighG, "High Gain", ru ("Яркость хвоста, ±12 дБ."), true);
        addKnob (5, ids::rvEqTilt,  "Tilt",      ru ("Наклон спектра вокруг 1 кГц: влево — темнее и теплее, вправо — светлее."), true);
        addKnob (5, ids::rvPan,     "Rev Pan",   ru ("Панорама реверберации."), true);
        addKnob (5, ids::dlPan,     "Dly Pan",   ru ("Панорама эха."), true);
        addKnob (5, ids::distance,  "Distance",  ru ("Удаление источника: позже и тише ранние отражения, темнее и тише сухой сигнал, больше комнаты."));
        addKnob (5, ids::wide,      "Wide",      ru ("Расширение за пределы колонок: усиление Side + декоррелированная добавка. Моно-сумма не меняется."));
    }

    closeBtn.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeBtn);
    showTab (0);
}

int AdvancedPanel::pageForButton (int i) { static const int order[6] = { 0, 5, 1, 4, 2, 3 }; return order[juce::jlimit (0, 5, i)]; }

juce::Rectangle<int> AdvancedPanel::tabBounds (int i) const
{
    static const int w[6] = { 66, 84, 62, 68, 54, 64 };
    int x = 22; for (int k = 0; k < i; ++k) x += w[k] + 4;
    return { x, 18, w[juce::jlimit (0, 5, i)], 26 };
}

void AdvancedPanel::showTab (int t)
{
    tab = t;
    for (int p = 0; p < 6; ++p)
        for (auto& c : pages[p]) c->setVisible (p == t);
    ratioCombo->setVisible (t == 1);
    ratioLabel.setVisible (t == 1);
    resized();
    repaint();
}

void AdvancedPanel::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < 6; ++i)
        if (tabBounds (i).contains (e.getPosition())) showTab (pageForButton (i));
}

void AdvancedPanel::updateEnablement (int mode, int style)
{
    if (detuneKnob) detuneKnob->setEnabled (modeHasPitch (mode));
    if (duckKnob) duckKnob->setEnabled (modeHasDuck (mode));
    if (duckRelKnob) duckRelKnob->setEnabled (modeHasDuck (mode));
    ratioCombo->setEnabled (style == (int) DelayStyle::Ratio);
    for (auto* c : tapComponents) c->setEnabled (style == (int) DelayStyle::Quad);
    const bool rhy = style == (int) DelayStyle::Rhythm;
    if (rhythmCombo) rhythmCombo->setEnabled (rhy);
    for (auto* k : rhythmKnobs) k->setEnabled (rhy);
    for (auto* k : grooveKnobs) k->setEnabled (styleHasGroove (style));
    if (tab == 4) repaint();
}

void AdvancedPanel::paint (juce::Graphics& g)
{
    theme::drawGlass (g, getLocalBounds().toFloat().reduced (6.0f), 14.0f);
    for (int i = 0; i < 6; ++i)
    {
        const int pg = pageForButton (i);
        const auto r = tabBounds (i).toFloat();
        if (pg == tab) { g.setColour (theme::amber.withAlpha (0.16f)); g.fillRoundedRectangle (r, 13.0f); g.setColour (theme::amber.withAlpha (0.5f)); g.drawRoundedRectangle (r, 13.0f, 1.0f); }
        g.setFont (theme::caps (10.0f, 0.15f));
        g.setColour (pg == tab ? theme::amber : theme::textDim);
        g.drawText (tabNames[pg], r, juce::Justification::centred, false);
    }
    g.setFont (theme::font (11.0f));
    g.setColour (theme::textFaint);
    const juce::String hints[] = {
        ru ("Затухание по полосам, модуляция и диффузия хвоста."),
        ru ("Характер, модуляция, диффузия, питч, дакинг и фильтрация петли обратной связи."),
        ru ("Четыре независимых тапа — активны в стиле Quad."),
        ru ("Порядок движков, выходной уровень и защитный лимитер."),
        ru ("Rhythm Echo (стиль Rhythm), Groove / Feel / Accent и Prime Numbers."),
        ru ("Красящий EQ хвоста (Stereo / Mid / Side), панорама движков, Distance и Wide.")
    };
    g.drawText (hints[tab], 20, getHeight() - 34, getWidth() - 140, 18, juce::Justification::left, true);
    if (tab == 2)
    {
        g.setFont (theme::caps (9.5f, 0.1f));
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (theme::line);
            g.drawHorizontalLine (60 + i * 116 + 112, 20.0f, (float) getWidth() - 20.0f);
        }
    }
    if (tab == 4)
    {
        // pattern preview: 16-step bar, heads as bars (height = Shape curve), dimmed when not in Rhythm style
        const auto& prm = proc.getParams();
        const bool rhy = (int) prm.dlStyle->load() == (int) DelayStyle::Rhythm;
        DelayParams dp; dp.style = (int) DelayStyle::Rhythm; dp.rhythmPattern = (int) prm.dlRhythm->load();
        dp.repeats = (int) prm.dlRepeats->load(); dp.shape = prm.dlShape->load(); dp.feedback = 0.0f; dp.timeMs = 100.0f; dp.feel = 0.0f;
        float times[32], lv[32];
        const int n = computeEchoTimeline (dp, times, lv, 16);
        auto area = juce::Rectangle<float> (20.0f, 300.0f, (float) getWidth() - 40.0f, 150.0f);
        g.setColour (theme::panelHi); g.fillRoundedRectangle (area, 3.0f);
        g.setColour (theme::line); g.drawRoundedRectangle (area, 3.0f, 1.0f);
        auto plot = area.reduced (14.0f, 16.0f);
        const float maxStep = 18.0f;
        for (int k = 0; k <= 16; ++k)
        {
            const float x = plot.getX() + plot.getWidth() * (float) k / maxStep;
            g.setColour (k % 4 == 0 ? theme::lineHi : theme::line);
            g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        }
        g.setColour (theme::text.withAlpha (0.8f));
        g.fillRect (plot.getX() - 1.5f, plot.getY(), 3.0f, plot.getHeight());     // the dry hit
        float mx = 0.0f; for (int k = 0; k < n; ++k) mx = std::max (mx, lv[k]);
        for (int k = 0; k < n; ++k)
        {
            const float steps = times[k] / 100.0f;
            const float x = plot.getX() + plot.getWidth() * steps / maxStep;
            const float h = plot.getHeight() * (mx > 0.0f ? lv[k] / mx : 0.0f);
            const auto col = theme::dlHot1.interpolatedWith (theme::dlHot2, (float) k / 15.0f).withMultipliedAlpha (rhy ? 1.0f : 0.35f);
            g.setColour (col.withAlpha (rhy ? 0.25f : 0.1f));
            g.fillRect (x - 4.0f, plot.getBottom() - h, 8.0f, h);
            g.setColour (col);
            g.fillRect (x - 1.5f, plot.getBottom() - h, 3.0f, h);
        }
        g.setFont (theme::caps (9.0f, 0.12f));
        g.setColour (theme::textDim);
        g.drawText (rhy ? "PATTERN  (1 BAR = 16 STEPS, STEP = DELAY TIME)" : ru ("ПАТТЕРН  —  выбери стиль Rhythm в панели Delay"),
                    area.reduced (10.0f, 2.0f).removeFromTop (14.0f).toNearestInt(), juce::Justification::left, false);
    }
    if (tab == 5)
    {
        g.setFont (theme::font (11.5f));
        g.setColour (theme::textDim);
        g.drawFittedText (ru ("EQ стоит после хвоста и красит только реверберацию.\nDistance и Wide также вынесены на сцену большими ручками."),
                          juce::Rectangle<int> (getWidth() - 208, 104, 188, 120), juce::Justification::topLeft, 6);
    }
    if (tab == 3)
    {
        g.setFont (theme::font (12.0f));
        g.setColour (theme::textDim);
        g.drawFittedText (ru ("Parallel — оба эффекта обрабатывают сухой сигнал независимо.\n") +
                          ru ("Reverb > Delay — эхо повторяет уже реверберированный звук.\n") +
                          ru ("Delay > Reverb — реверберация окутывает каждое повторение.\n") +
                          ru ("Отдельные Bypass — кнопки питания на панелях Reverb и Delay."),
                          juce::Rectangle<int> (20, 260, getWidth() - 40, 90), juce::Justification::topLeft, 5);
    }
}

void AdvancedPanel::resized()
{
    closeBtn.setBounds (getWidth() - 96, 16, 76, 26);
    auto area = getLocalBounds().reduced (20).withTrimmedTop (44).withTrimmedBottom (30);
    if (tab == 0 || tab == 1)
    {
        const int cols = 6, cw = area.getWidth() / cols, rh = 116;
        auto& pg = pages[tab];
        for (size_t i = 0; i < pg.size(); ++i)
            pg[i]->setBounds (area.getX() + (int) (i % cols) * cw, area.getY() + (int) (i / cols) * rh, cw, rh - 4);
        if (tab == 1)
        {
            ratioLabel.setBounds (area.getX() + 4, area.getY() + 2 * rh + 8, 80, 16);
            ratioCombo->setBounds (area.getX() + 4, area.getY() + 2 * rh + 26, 180, 26);
        }
    }
    else if (tab == 2)
    {
        auto& pg = pages[2];
        for (int i = 0; i < 4; ++i)
        {
            auto row = juce::Rectangle<int> (area.getX(), area.getY() + 4 + i * 116, area.getWidth(), 108);
            pg[(size_t) i * 4]->setBounds (row.removeFromLeft (90).withSizeKeepingCentre (76, 28));
            for (int k = 1; k < 4; ++k) pg[(size_t) i * 4 + (size_t) k]->setBounds (row.removeFromLeft (100));
        }
    }
    else if (tab == 4)
    {
        auto& pg = pages[4];
        pg[0]->setBounds (area.getX() + 4, area.getY() + 40, 190, 26);     // pattern
        const int cw = 92;
        for (size_t i = 1; i < 6; ++i)
            pg[i]->setBounds (area.getX() + 200 + (int) (i - 1) % 4 * cw, area.getY() + (int) ((i - 1) / 4) * 112, cw, 108);
        pg[6]->setBounds (area.getX() + 4, area.getY() + 120, 90, 28);     // prime
    }
    else if (tab == 5)
    {
        auto& pg = pages[5];
        pg[0]->setBounds (area.getX(), area.getY() + 4, area.getWidth() - 200, 168);        // EQ graph
        pg[1]->setBounds (area.getRight() - 188, area.getY() + 8, 188, 28);                  // mode
        // knobs: EQ row (7) then placement row (4)
        const int cw = area.getWidth() / 7;
        for (size_t i = 2; i < 9; ++i)
            pg[i]->setBounds (area.getX() + (int) (i - 2) * cw, area.getY() + 184, cw, 104);
        for (size_t i = 9; i < 13; ++i)
            pg[i]->setBounds (area.getX() + (int) (i - 9) * cw, area.getY() + 300, cw, 104);
    }
    else
    {
        auto& pg = pages[3];
        pg[0]->setBounds (area.getX(), area.getY() + 10, area.getWidth(), 30);
        pg[1]->setBounds (area.getX(), area.getY() + 60, 100, 110);
        pg[2]->setBounds (area.getX() + 120, area.getY() + 100, 100, 28);
        pg[3]->setBounds (area.getX() + 240, area.getY() + 60, 100, 110);
    }
}

//==============================================================================
// Small widgets
//==============================================================================
PillSlider::PillSlider (APVTS& s, const juce::String& paramId, const juce::String& labelText, juce::Colour c1, juce::Colour c2, const juce::String& tip)
    : param (s.getParameter (paramId)), label (labelText), col1 (c1), col2 (c2)
{
    setTooltip (tip);
    att = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v) { value = param->convertTo0to1 (v); repaint(); }, s.undoManager);
    att->sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}
juce::Rectangle<float> PillSlider::track() const
{
    auto r = getLocalBounds().toFloat();
    r.removeFromLeft (40.0f); r.removeFromRight (40.0f);
    return r.withSizeKeepingCentre (r.getWidth(), 4.0f);
}
void PillSlider::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setFont (theme::caps (8.5f, 0.18f));
    g.setColour (theme::textDim);
    g.drawText (label, r.removeFromLeft (40.0f), juce::Justification::centredLeft, false);
    g.setFont (theme::mono (10.0f));
    g.setColour (theme::text.withAlpha (0.85f));
    g.drawText (param->getCurrentValueAsText(), r.removeFromRight (40.0f), juce::Justification::centredRight, false);
    const auto t = track();
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (t, 2.0f);
    const float x = t.getX() + t.getWidth() * value;
    g.setGradientFill (juce::ColourGradient (col1, t.getX(), 0, col2, t.getRight(), 0, false));
    g.fillRoundedRectangle (t.withRight (x), 2.0f);
    g.setColour (col2.withAlpha (isMouseOverOrDragging() ? 0.35f : 0.18f));
    g.fillEllipse (x - 8.0f, t.getCentreY() - 8.0f, 16.0f, 16.0f);
    g.setColour (theme::text);
    g.fillEllipse (x - 4.0f, t.getCentreY() - 4.0f, 8.0f, 8.0f);
}
void PillSlider::mouseDown (const juce::MouseEvent& e)
{
    att->beginGesture();
    dragStartValue = value;
    const auto t = track();
    if (t.expanded (0.0f, 10.0f).contains (e.position))
        att->setValueAsPartOfGesture (param->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, (e.position.x - t.getX()) / t.getWidth())));
    dragStartValue = value;
}
void PillSlider::mouseDrag (const juce::MouseEvent& e)
{
    const float sens = e.mods.isShiftDown() ? 0.2f : 1.0f;
    const float v = juce::jlimit (0.0f, 1.0f, dragStartValue + sens * (float) e.getDistanceFromDragStartX() / track().getWidth());
    att->setValueAsPartOfGesture (param->convertFrom0to1 (v));
}
void PillSlider::mouseUp (const juce::MouseEvent&) { att->endGesture(); }
void PillSlider::mouseDoubleClick (const juce::MouseEvent&) { att->setValueAsCompleteGesture (param->convertFrom0to1 (param->getDefaultValue())); }

void PresetNameButton::paintButton (juce::Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat();
    if (over) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (r, 8.0f); }
    juce::AttributedString as;
    as.setJustification (juce::Justification::centred);
    as.append (name, theme::sans (13.5f, theme::Medium), theme::text);
    if (modified) as.append (" *", theme::sans (13.5f, theme::Medium), theme::amber);
    if (cat.isNotEmpty()) as.append ("   " + cat.toUpperCase(), theme::caps (8.5f, 0.2f), theme::textFaint);
    as.draw (g, r.reduced (6.0f, 0.0f));
}

//==============================================================================
// Editor
//==============================================================================
namespace
{
    const juce::Rectangle<int> kStage { 300, 56, 600, 604 };
}

UdivlaizerEditor::UdivlaizerEditor (UdivlaizerProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    content.owner = this;
    addAndMakeVisible (content);
    auto& s = proc.apvts;

    // ---------- scene (full bleed, bottom-most)
    viz = std::make_unique<HouseVisualizer> (proc);
    content.addAndMakeVisible (*viz);

    // ---------- chrome (glass) above the scene
    int w = 0;
    for (auto* c : { &chromeTop, &chromeLeft, &chromeRight, &chromeDock })
    {
        c->owner = this; c->which = w++;
        c->setBufferedToImage (true);   // static glass (shadow, gradients, grain): cached, not redrawn under every knob change
        content.addAndMakeVisible (*c);
    }
    chromeTop.setOpaque (true);

    // ---------- header
    for (auto* b : std::initializer_list<juce::Component*> { &prevBtn, &nextBtn, &presetBtn, &randomBtn, &saveBtn, &menuBtn, &aBtn, &bBtn, &copyAbBtn, &undoBtn, &redoBtn })
        content.addAndMakeVisible (*b);
    presetBtn.setTooltip (ru ("Выбор пресета по категориям"));
    aBtn.setTooltip (ru ("Слот сравнения A"));
    bBtn.setTooltip (ru ("Слот сравнения B"));
    copyAbBtn.setTooltip (ru ("Скопировать текущие настройки в другой слот"));
    prevBtn.onClick = [this] { proc.presets.previous(); };
    nextBtn.onClick = [this] { proc.presets.next(); };
    randomBtn.onClick = [this] { proc.presets.random(); };
    presetBtn.onClick = [this] { showPresetMenu(); };
    content.addAndMakeVisible (artistBtn);
    artistBtn.setClickingTogglesState (false);
    artistBtn.getProperties().set ("accent", (juce::int64) theme::rose.getARGB());
    artistBtn.getProperties().set ("tiny", true);
    artistBtn.setTooltip (ru ("Режим артиста: реверберация и дилей в духе Nettspend, OsamaSon, FENDIGLOCK, AUGUST, Pittkiid, pradabagshawty и других.\nСтавит обе секции сразу; это интерпретация жанрового звучания, не копия сессий."));
    artistBtn.onClick = [this] { showArtistMenu(); };
    menuBtn.onClick = [this] { showFileMenu(); };
    saveBtn.onClick = [this]
    {
        if (proc.presets.isCurrentFactory()) PresetBrowser::showSaveAsDialog (proc.presets, this);
        else proc.presets.saveCurrent();
    };
    aBtn.onClick = [this] { proc.presets.selectAB (0); };
    bBtn.onClick = [this] { proc.presets.selectAB (1); };
    copyAbBtn.onClick = [this] { proc.presets.copyCurrentToOtherSlot(); };
    undoBtn.onClick = [this] { proc.undoManager.undo(); };
    redoBtn.onClick = [this] { proc.undoManager.redo(); };
    outSlider = std::make_unique<PillSlider> (s, ids::outGain, "OUT", theme::copper, theme::rvHot1, ru ("Общий выходной уровень (двойной клик — 0 дБ)"));
    bypassBtn = std::make_unique<PowerButton> (s, ids::masterBypass, ru ("Общий обход плагина (плавный, без щелчков). Подсвечен = обход включён."), theme::rose);
    meter.setTooltip (ru ("Пиковый уровень выхода (клик — сброс удержания)"));
    for (auto* c : std::initializer_list<juce::Component*> { outSlider.get(), bypassBtn.get(), &meter }) content.addAndMakeVisible (*c);

    // ---------- reverb card
    rvPower = std::make_unique<PowerButton> (s, ids::rvOn, ru ("Включить / обойти Reverb"), theme::rvHot1);
    rvFreeze = std::make_unique<FreezeButton> (s, ids::rvFreeze, ru ("Freeze: бесконечный хвост. Вход отключается, звучащее пространство замирает. Дом покрывается инеем."));
    rvAlgo = std::make_unique<ParamCombo> (s, ids::rvAlgo, ru ("Алгоритм реверберации (20 структур) — определяет и архитектуру дома"));
    rvColor = std::make_unique<SegmentedChoice> (s, ids::rvColor, colorModeNames(), theme::rvHot1);
    rvColor->setTooltip (ru ("Цветовой режим: 1970s — тёмный, ~10-бит; 1980s — ~12-бит, полоса 10.5 кГц; NOW — полная полоса."));
    curve = std::make_unique<DecayCurveEditor> (proc);
    eqCurve = std::make_unique<EqCurveEditor> (proc);
    for (auto* c : std::initializer_list<juce::Component*> { rvPower.get(), rvFreeze.get(), rvAlgo.get(), rvColor.get(), curve.get() }) content.addAndMakeVisible (*c);
    content.addChildComponent (*eqCurve);
    for (auto* b : { &curveDecayBtn, &curveEqBtn })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (4712);
        b->getProperties().set ("accent", (juce::int64) theme::rvHot1.getARGB());
        b->getProperties().set ("tiny", true);
        content.addAndMakeVisible (*b);
    }
    curveDecayBtn.setTooltip (ru ("График затухания по частотам"));
    curveEqBtn.setTooltip (ru ("Красящий EQ хвоста: низкая полка, колокол, высокая полка"));
    curveDecayBtn.setToggleState (true, juce::dontSendNotification);
    curveDecayBtn.onClick = [this] { showCurve (false); };
    curveEqBtn.onClick = [this] { showCurve (true); };
    for (const auto& d : kReverbHero)
    {
        rvHero.push_back (std::make_unique<Knob> (s, d.id, d.label, juce::String::fromUTF8 (d.tip), d.bipolar, KnobKind::HeroReverb));
        content.addAndMakeVisible (*rvHero.back());
    }
    for (const auto& d : kReverbSmall)
    {
        rvKnobs.push_back (std::make_unique<Knob> (s, d.id, d.label, juce::String::fromUTF8 (d.tip), d.bipolar, KnobKind::SmallReverb));
        content.addAndMakeVisible (*rvKnobs.back());
    }

    // ---------- delay card
    dlPower = std::make_unique<PowerButton> (s, ids::dlOn, ru ("Включить / обойти Delay"), theme::dlHot1);
    dlFreeze = std::make_unique<FreezeButton> (s, ids::dlFreeze, ru ("Freeze: петля задержки замыкается без потерь, вход отключается — бесконечный повтор."));
    dlStyle = std::make_unique<ParamCombo> (s, ids::dlStyle, ru ("Стиль: Single, Dual, Ratio, Ping Pong, Quad, Rhythm"));
    dlMode = std::make_unique<ParamCombo> (s, ids::dlMode, ru ("Режим (характер) задержки — 20 вариантов"));
    dlDiv = std::make_unique<ParamCombo> (s, ids::dlDiv, ru ("Деление такта при включённом SYNC"));
    syncBtn = std::make_unique<ParamToggle> (s, ids::dlSync, "SYNC", ru ("Синхронизация с темпом проекта"));
    primeBtn = std::make_unique<ParamToggle> (s, ids::dlPrime, "PRIME", ru ("Prime Numbers: длины задержек — разные простые числа сэмплов, повторы не складываются в резонанс."));
    for (auto* b : { syncBtn.get(), primeBtn.get() }) b->getProperties().set ("accent", (juce::int64) theme::dlHot1.getARGB());
    tapBtn.onClick = [this] { handleTap(); };
    timeline = std::make_unique<EchoTimeline> (proc);
    for (auto* c : std::initializer_list<juce::Component*> { dlPower.get(), dlFreeze.get(), dlStyle.get(), dlMode.get(), dlDiv.get(), syncBtn.get(), primeBtn.get(), &tapBtn, timeline.get() })
        content.addAndMakeVisible (*c);
    for (const auto& d : kDelayHero)
    {
        dlHero.push_back (std::make_unique<Knob> (s, d.id, d.label, juce::String::fromUTF8 (d.tip), d.bipolar, KnobKind::HeroDelay));
        content.addAndMakeVisible (*dlHero.back());
        if (juce::String (d.id) == ids::dlTime) dlTimeKnob = dlHero.back().get();
    }
    for (const auto& d : kDelaySmall)
    {
        dlKnobs.push_back (std::make_unique<Knob> (s, d.id, d.label, juce::String::fromUTF8 (d.tip), d.bipolar, KnobKind::SmallDelay));
        content.addAndMakeVisible (*dlKnobs.back());
        const juce::String id (d.id);
        if (id == ids::dlPitch) dlPitchKnob = dlKnobs.back().get();
        if (id == ids::dlGroove) dlGrooveKnob = dlKnobs.back().get();
        if (id == ids::dlAccent) dlAccentKnob = dlKnobs.back().get();
    }

    // ---------- dock
    for (auto* b : { &viewBoth, &viewRv, &viewDl })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (4711);
        content.addAndMakeVisible (*b);
    }
    viewBoth.setTooltip (ru ("Обе панели: Reverb слева, Delay справа"));
    viewRv.setTooltip (ru ("Только Reverb: панель Delay скрыта, сцена крупнее, в ней только дом"));
    viewDl.setTooltip (ru ("Только Delay: панель Reverb скрыта, сцена крупнее, в ней копии-эхо"));
    viewBoth.onClick = [this] { setViewMode (0); };
    viewRv.onClick   = [this] { setViewMode (1); };
    viewDl.onClick   = [this] { setViewMode (2); };
    routing = std::make_unique<SegmentedChoice> (s, ids::routing, juce::StringArray { "PARALLEL", "REV > DLY", "DLY > REV" }, theme::rose);
    routing->setTooltip (ru ("Маршрутизация: параллельно, Reverb затем Delay, Delay затем Reverb"));
    bleedSlider = std::make_unique<PillSlider> (s, ids::bleed, "BLEED", theme::rvHot1, theme::dlHot1,
                                                ru ("Bleed: перекрёстная связь движков — эхо уходит в реверберацию, хвост возвращается в Delay (с авто-контролем уровня)."));
    for (auto* c : std::initializer_list<juce::Component*> { routing.get(), bleedSlider.get(), &advancedBtn, &browserBtn }) content.addAndMakeVisible (*c);

    // ---------- space macros: bottom centre of the stage, above the dock
    distanceKnob = std::make_unique<Knob> (s, ids::distance, "Distance",
        ru ("Distance — отодвинуть звук вглубь / за спину слушателя.\nСухой сигнал темнеет и тише, ранние отражения слабеют и приходят позже, хвост получает поглощение воздуха и больше веса. Сцена отъезжает и уходит в туман."),
        false, KnobKind::SpaceMacro);
    wideKnob = std::make_unique<Knob> (s, ids::wide, "Wide",
        ru ("Wide — разнести эффекты за пределы колонок.\nУсиливает боковую (Side) составляющую реверберации и эха и добавляет декоррелированный слой. Моно-сумма не меняется. На земле перед домом дуга стерео-поля выходит за отметки колонок."),
        false, KnobKind::SpaceMacro);
    for (auto* k : { distanceKnob.get(), wideKnob.get() })
    {
        k->setBufferedToImage (true);   // drawn once per value change, not on every scene frame below it
        content.addAndMakeVisible (*k);
    }

    advanced = std::make_unique<AdvancedPanel> (proc);
    browser = std::make_unique<PresetBrowser> (proc.presets);
    content.addChildComponent (*advanced);
    content.addChildComponent (*browser);
    advanced->onClose = [this] { advanced->setVisible (false); advancedBtn.setToggleState (false, juce::dontSendNotification); viz->setPaused (false); distanceKnob->setVisible (true); wideKnob->setVisible (true); };
    browser->onClose = [this] { browser->setVisible (false); browserBtn.setToggleState (false, juce::dontSendNotification); viz->setPaused (false); distanceKnob->setVisible (true); wideKnob->setVisible (true); };
    advancedBtn.onClick = [this] { toggleOverlay (*advanced); };
    browserBtn.onClick = [this] { toggleOverlay (*browser); };

    rvCard = { &chromeLeft, rvPower.get(), rvFreeze.get(), rvAlgo.get(), rvColor.get(), &curveDecayBtn, &curveEqBtn };
    for (auto& k : rvHero) rvCard.push_back (k.get());
    for (auto& k : rvKnobs) rvCard.push_back (k.get());
    dlCard = { &chromeRight, dlPower.get(), dlFreeze.get(), dlStyle.get(), dlMode.get(), dlDiv.get(), syncBtn.get(), primeBtn.get(), &tapBtn, timeline.get() };
    for (auto& k : dlHero) dlCard.push_back (k.get());
    for (auto& k : dlKnobs) dlCard.push_back (k.get());

    viewMode = juce::jlimit (0, 2, proc.uiView.load());
    setViewMode (viewMode);
    proc.presets.addChangeListener (this);
    updatePresetLabel();

    setResizable (true, true);
    setResizeLimits (840, 504, 1800, 1080);
    getConstrainer()->setFixedAspectRatio ((double) kW / (double) kH);
    setSize (kW, kH);
    startTimerHz (20);
}

UdivlaizerEditor::~UdivlaizerEditor()
{
    stopTimer();
    proc.presets.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void UdivlaizerEditor::toggleOverlay (juce::Component& c)
{
    const bool show = ! c.isVisible();
    advanced->setVisible (false); browser->setVisible (false);
    advancedBtn.setToggleState (false, juce::dontSendNotification);
    browserBtn.setToggleState (false, juce::dontSendNotification);
    c.setVisible (show);
    if (show) c.toFront (false);
    (&c == advanced.get() ? advancedBtn : browserBtn).setToggleState (show, juce::dontSendNotification);
    viz->setPaused (show);   // the stage is covered: no need to animate it
    distanceKnob->setVisible (! show);
    wideKnob->setVisible (! show);
}

void UdivlaizerEditor::setViewMode (int mode)
{
    viewMode = juce::jlimit (0, 2, mode);
    proc.uiView.store (viewMode);
    viewBoth.setToggleState (viewMode == 0, juce::dontSendNotification);
    viewRv.setToggleState (viewMode == 1, juce::dontSendNotification);
    viewDl.setToggleState (viewMode == 2, juce::dontSendNotification);
    viz->setView (viewMode == 1 ? HouseVisualizer::View::Reverb : viewMode == 2 ? HouseVisualizer::View::Delay : HouseVisualizer::View::Both);
    for (auto* c : rvCard) c->setVisible (viewMode != 2);
    for (auto* c : dlCard) c->setVisible (viewMode != 1);
    const bool eq = curveEqBtn.getToggleState();
    curve->setVisible (viewMode != 2 && ! eq);
    eqCurve->setVisible (viewMode != 2 && eq);
    layoutContent();
    content.repaint();
}

void UdivlaizerEditor::resized()
{
    const float sc = (float) getWidth() / (float) kW;
    content.setBounds (0, 0, kW, kH);
    content.setTransform (juce::AffineTransform::scale (sc));
}

void UdivlaizerEditor::layoutContent()
{
    // the stage takes the space of a hidden card; the dock and the space macros stay centred on it
    const auto stageR = viewMode == 1 ? juce::Rectangle<int> (300, 56, 900, 604)
                      : viewMode == 2 ? juce::Rectangle<int> (0, 56, 900, 604) : kStage;
    const int dx = stageR.getCentreX() - kStage.getCentreX();
    viz->setBounds (0, 0, kW, kH);
    viz->setStage (stageR);
    chromeTop.setBounds (0, 0, kW, 56);
    chromeLeft.setBounds (0, 56, 300, 664);
    chromeRight.setBounds (900, 56, 300, 664);
    chromeDock.setBounds (300 + dx, 660, 600, 60);

    // header
    prevBtn.setBounds (336, 15, 26, 26);
    presetBtn.setBounds (364, 14, 200, 28);
    nextBtn.setBounds (566, 15, 26, 26);
    randomBtn.setBounds (602, 15, 26, 26);
    saveBtn.setBounds (630, 15, 26, 26);
    menuBtn.setBounds (658, 15, 26, 26);
    artistBtn.setBounds (693, 16, 60, 24);
    aBtn.setBounds (778, 16, 26, 24);
    bBtn.setBounds (806, 16, 26, 24);
    copyAbBtn.setBounds (836, 16, 40, 24);
    undoBtn.setBounds (890, 15, 26, 26);
    redoBtn.setBounds (918, 15, 26, 26);
    outSlider->setBounds (958, 14, 118, 28);
    bypassBtn->setBounds (1082, 14, 28, 28);
    meter.setBounds (1116, 16, 74, 24);

    // reverb card (glass card x 12..288)
    rvPower->setBounds (22, 78, 26, 26);
    rvFreeze->setBounds (194, 79, 82, 24);
    rvAlgo->setBounds (24, 114, 252, 28);
    rvColor->setBounds (24, 148, 252, 24);
    placeGrid (rvHero, { 20, 182, 260, 126 }, 3, 126);
    curve->setBounds (24, 314, 252, 94);
    eqCurve->setBounds (24, 314, 252, 94);
    curveDecayBtn.setBounds (196, 317, 40, 15);
    curveEqBtn.setBounds (238, 317, 32, 15);
    placeGrid (rvKnobs, { 24, 418, 252, 264 }, 4, 88);

    // delay card (glass card x 908..1184)
    dlPower->setBounds (918, 78, 26, 26);
    dlFreeze->setBounds (1090, 79, 82, 24);
    dlStyle->setBounds (920, 114, 124, 28);
    dlMode->setBounds (1048, 114, 124, 28);
    syncBtn->setBounds (920, 148, 48, 24);
    dlDiv->setBounds (972, 148, 106, 24);
    primeBtn->setBounds (1082, 148, 54, 24);
    tapBtn.setBounds (1140, 147, 32, 26);
    placeGrid (dlHero, { 916, 182, 260, 126 }, 3, 126);
    timeline->setBounds (920, 314, 252, 94);
    placeGrid (dlKnobs, { 920, 418, 252, 264 }, 4, 88);

    // dock (glass capsule x 316..884, y 664..708)
    viewBoth.setBounds (326 + dx, 671, 46, 30);
    viewRv.setBounds (374 + dx, 671, 56, 30);
    viewDl.setBounds (432 + dx, 671, 50, 30);
    routing->setBounds (490 + dx, 670, 180, 32);
    bleedSlider->setBounds (680 + dx, 672, 122, 28);
    advancedBtn.setBounds (812 + dx, 673, 26, 26);   // icons stay inside the capsule (it ends at 884)
    browserBtn.setBounds (842 + dx, 673, 26, 26);

    // space macros (stage bottom centre, just above the dock)
    distanceKnob->setBounds (474 + dx, 520, 116, 138);
    wideKnob->setBounds (610 + dx, 520, 116, 138);

    advanced->setBounds (306 + dx, 64, 588, 590);
    browser->setBounds (306 + dx, 64, 588, 590);
}

void UdivlaizerEditor::showCurve (bool eq)
{
    curve->setVisible (! eq);
    eqCurve->setVisible (eq);
    curveDecayBtn.toFront (false);
    curveEqBtn.toFront (false);
}

void UdivlaizerEditor::paint (juce::Graphics& g) { g.fillAll (theme::bg); }

void UdivlaizerEditor::paintChrome (juce::Graphics& g, int which)
{
    const auto& prm = proc.getParams();
    if (which == 0)
    {
        // ---- header strip
        auto r = chromeTop.getLocalBounds().toFloat();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff121014), 0, 0, juce::Colour (0xff0c0b0e), 0, r.getBottom(), false));
        g.fillRect (r);
        g.setTiledImageFill (theme::grain(), 0, 0, 0.03f);
        g.fillRect (r);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine ((int) r.getBottom() - 1, 0.0f, r.getRight());

        // logo: house glyph + phantom + wordmark
        juce::Path house;
        house.startNewSubPath (20.0f, 39.0f); house.lineTo (20.0f, 26.0f); house.lineTo (29.5f, 17.0f);
        house.lineTo (39.0f, 26.0f); house.lineTo (39.0f, 39.0f); house.closeSubPath();
        g.setGradientFill (juce::ColourGradient (theme::rvHot1.withAlpha (0.35f), 29.0f, 30.0f, theme::rvHot1.withAlpha (0.0f), 29.0f, 50.0f, true));
        g.fillPath (house);
        g.setColour (theme::rvHot1);
        g.strokePath (house, juce::PathStrokeType (1.4f, juce::PathStrokeType::mitered));
        g.setColour (theme::dlHot1.withAlpha (0.55f));
        juce::Path ghost; ghost.startNewSubPath (43.0f, 39.0f); ghost.lineTo (43.0f, 28.0f); ghost.lineTo (48.5f, 22.5f);
        g.strokePath (ghost, juce::PathStrokeType (1.0f));
        g.setFont (theme::sans (19.0f, theme::Light, 0.36f));
        g.setColour (theme::text);
        g.drawText ("UDIVLAIZER", 60, 11, 220, 24, juce::Justification::left, false);
        g.setFont (theme::caps (7.5f, 0.42f));
        g.setColour (theme::textFaint);
        g.drawText ("SPACE  &  ECHO  INSTRUMENT", 61, 34, 220, 11, juce::Justification::left, false);

        // capsules
        auto capsule = [&g] (juce::Rectangle<float> c)
        {
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillRoundedRectangle (c, c.getHeight() * 0.5f);
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.drawRoundedRectangle (c.reduced (0.5f), c.getHeight() * 0.5f, 1.0f);
        };
        capsule ({ 330.0f, 11.0f, 428.0f, 34.0f });
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawVerticalLine (597, 18.0f, 38.0f);
        g.drawVerticalLine (688, 18.0f, 38.0f);
        capsule ({ 772.0f, 11.0f, 108.0f, 34.0f });
        capsule ({ 886.0f, 11.0f, 62.0f, 34.0f });
        return;
    }

    if (which == 1 || which == 2)
    {
        const bool rv = which == 1;
        auto card = rv ? juce::Rectangle<float> (12.0f, 10.0f, 276.0f, 642.0f) : juce::Rectangle<float> (8.0f, 10.0f, 276.0f, 642.0f);
        const bool on = (rv ? prm.rvOn : prm.dlOn)->load() > 0.5f;
        const auto accent = rv ? theme::rvHot1 : theme::dlHot1;
        theme::drawGlass (g, card, 16.0f, accent);
        // accent hairline under the header
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (on ? 0.45f : 0.12f), card.getX() + 16.0f, 0, accent.withAlpha (0.0f), card.getRight() - 16.0f, 0, false));
        g.fillRect (card.getX() + 14.0f, 52.0f, card.getWidth() - 28.0f, 1.0f);
        g.setFont (theme::sans (12.5f, theme::SemiBold, 0.34f));
        g.setColour (on ? accent : theme::textFaint);
        g.drawText (rv ? "REVERB" : "DELAY", (int) card.getX() + 42, 22, 120, 26, juce::Justification::left, false);
        if (! on)
        {
            g.setFont (theme::caps (7.5f, 0.3f));
            g.setColour (theme::textFaint);
            g.drawText ("BYPASSED", (int) card.getX() + 42, 40, 120, 10, juce::Justification::left, false);
        }
        // section captions
        g.setFont (theme::caps (7.5f, 0.32f));
        g.setColour (theme::textFaint);
        const int cx = (int) card.getX() + 12;
        g.drawText (rv ? "SHAPE" : "CHARACTER", cx, 352, 100, 10, juce::Justification::left, false);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawHorizontalLine (357, (float) cx + (rv ? 46.0f : 72.0f), card.getRight() - 12.0f);
        return;
    }

    // ---- dock capsule
    auto d = juce::Rectangle<float> (16.0f, 4.0f, 568.0f, 44.0f);
    theme::drawGlass (g, d, 22.0f, {}, 0.03f);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    for (float x : { 185.0f, 376.0f, 506.0f }) g.drawVerticalLine ((int) x, 14.0f, 38.0f);
}

void UdivlaizerEditor::updatePresetLabel()
{
    auto& pm = proc.presets;
    juce::String cat;
    if (pm.getCurrentIndex() >= 0 && pm.getCurrentIndex() < (int) pm.getPresets().size())
        cat = pm.getPresets()[(size_t) pm.getCurrentIndex()].category;
    presetBtn.set (pm.getCurrentName(), cat, pm.isModified());
    artistBtn.setToggleState (cat == "Artist", juce::dontSendNotification);
    aBtn.setToggleState (pm.getABSlot() == 0, juce::dontSendNotification);
    bBtn.setToggleState (pm.getABSlot() == 1, juce::dontSendNotification);
}

void UdivlaizerEditor::showPresetMenu()
{
    auto& pm = proc.presets;
    juce::PopupMenu menu;
    juce::StringArray cats;
    for (const auto& pr : pm.getPresets()) cats.addIfNotAlreadyThere (pr.category);
    for (const auto& c : cats)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < (int) pm.getPresets().size(); ++i)
            if (pm.getPresets()[(size_t) i].category == c)
                sub.addItem (i + 1, pm.getPresets()[(size_t) i].name, true, i == pm.getCurrentIndex());
        menu.addSubMenu (c, sub);
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetBtn),
                        [this] (int r) { if (r > 0) proc.presets.loadPreset (r - 1); });
}

void UdivlaizerEditor::showArtistMenu()
{
    auto& pm = proc.presets;
    juce::PopupMenu menu;
    menu.addSectionHeader (ru ("Reverb + Delay в стиле артиста"));
    const auto& ps = pm.getPresets();
    for (const auto& a : getArtistModes())
        for (int i = 0; i < (int) ps.size(); ++i)
            if (ps[(size_t) i].factory && ps[(size_t) i].name == a.preset)
            {
                juce::PopupMenu::Item it (juce::String::fromUTF8 (a.artist) + juce::String::fromUTF8 ("   \xc2\xb7   ") + juce::String::fromUTF8 (a.description));
                it.itemID = i + 1;
                it.isTicked = i == pm.getCurrentIndex();
                menu.addItem (it);
            }
    menu.addSeparator();
    menu.addItem (-1, ru ("Это интерпретация жанра, а не настройки из сессий артистов"), false);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (artistBtn).withMinimumWidth (420),
                        [this] (int r) { if (r > 0) proc.presets.loadPreset (r - 1); });
}

void UdivlaizerEditor::showFileMenu()
{
    auto& pm = proc.presets;
    juce::PopupMenu m;
    m.addItem (1, "Save As...");
    m.addItem (2, "Rename...", ! pm.isCurrentFactory());
    m.addItem (3, "Delete", ! pm.isCurrentFactory());
    m.addSeparator();
    m.addItem (4, "Open Preset Browser");
    m.addItem (5, "Open Preset Folder");
    m.addItem (6, "Rescan User Presets");
    m.addSeparator();
    m.addItem (7, "Reset to Init");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuBtn), [this] (int r)
    {
        auto& pr = proc.presets;
        switch (r)
        {
            case 1: PresetBrowser::showSaveAsDialog (pr, this); break;
            case 2: PresetBrowser::showRenameDialog (pr, this); break;
            case 3:
                juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon, "Delete preset", "Delete \"" + pr.getCurrentName() + "\"?",
                    "Delete", "Cancel", this, juce::ModalCallbackFunction::create ([this] (int res) { if (res == 1) proc.presets.deleteCurrent(); }));
                break;
            case 4: if (! browser->isVisible()) toggleOverlay (*browser); break;
            case 5: { auto d = PresetManager::getUserPresetDirectory(); d.createDirectory(); d.startAsProcess(); break; }
            case 6: pr.refreshUserPresets(); break;
            case 7: pr.loadPreset (0); break;
            default: break;
        }
    });
}

void UdivlaizerEditor::handleTap()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (! tapTimes.empty() && now - tapTimes.back() > 2000.0) tapTimes.clear();
    tapTimes.push_back (now);
    if (tapTimes.size() > 5) tapTimes.erase (tapTimes.begin());
    if (tapTimes.size() < 2) return;
    const double ms = (tapTimes.back() - tapTimes.front()) / (double) (tapTimes.size() - 1);
    auto set = [this] (const char* id, float v)
    {
        if (auto* pr = proc.apvts.getParameter (id)) { pr->beginChangeGesture(); pr->setValueNotifyingHost (pr->convertTo0to1 (v)); pr->endChangeGesture(); }
    };
    set (ids::dlSync, 0.0f);
    set (ids::dlTime, (float) juce::jlimit (1.0, 5000.0, ms));
}

void UdivlaizerEditor::timerCallback()
{
    auto& tel = proc.telemetry;
    const auto& prm = proc.getParams();
    meter.setLevels (tel.outL.load(), tel.outR.load());

    const bool sync = prm.dlSync->load() > 0.5f;
    const int mode = (int) prm.dlMode->load(), style = (int) prm.dlStyle->load();
    if (dlTimeKnob) dlTimeKnob->setEnabled (! sync);
    dlDiv->setEnabled (sync);
    if (dlPitchKnob) dlPitchKnob->setEnabled (modeHasPitch (mode));
    if (dlGrooveKnob) dlGrooveKnob->setEnabled (styleHasGroove (style));
    if (dlAccentKnob) dlAccentKnob->setEnabled (styleHasGroove (style));
    primeBtn->setEnabled (style != (int) DelayStyle::Rhythm);
    advanced->updateEnablement (mode, style);
    if (const double bpm = tel.bpm.load(); bpm != lastBpm)
    {
        lastBpm = bpm;
        syncBtn->setTooltip (ru ("Синхронизация с темпом проекта (сейчас ") + juce::String (bpm, 1) + " BPM)");
    }

    proc.presets.pollModified();
    undoBtn.setEnabled (proc.undoManager.canUndo());
    redoBtn.setEnabled (proc.undoManager.canRedo());
    if (! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
        proc.undoManager.beginNewTransaction();

    const bool overlay = advanced->isVisible() || browser->isVisible();
    if (distanceKnob->isVisible() == overlay) { distanceKnob->setVisible (! overlay); wideKnob->setVisible (! overlay); }

    const bool rvOn = prm.rvOn->load() > 0.5f, dlOn = prm.dlOn->load() > 0.5f;
    if (rvOn != lastRv) { chromeLeft.repaint(); lastRv = rvOn; }
    if (dlOn != lastDl) { chromeRight.repaint(); lastDl = dlOn; }
}
