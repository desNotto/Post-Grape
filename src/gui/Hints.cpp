#include "Hints.h"
#include <map>

namespace pg::ui
{
namespace
{
struct Text
{
    const char* en;
    const char* ru;
};

const std::map<juce::String, Text>& table()
{
    static const std::map<juce::String, Text> t = {
        // ---- Modules
        { "eq", { "Four bands per channel mode. Both cuts and TRIM apply to all modes.", "По четыре полосы на режим. Оба среза и TRIM общие." } },
        { "comp", { "Compresses only the low band below SPLIT. The pick attack stays open.",
                    "Сжимает только низкую полосу ниже SPLIT. Атака медиатора остаётся открытой." } },
        { "wide", { "Makes the double-track wider or narrower with Mid/Side. No delay, mono stays safe.",
                    "Делает даблтрек шире или уже через Mid/Side. Без задержки, моно остаётся безопасным." } },
        { "mono", { "Makes the low end mono below FREQ. No phase cancellation.",
                    "Делает низ моно ниже FREQ. Без фазового подавления." } },
        { "pan", { "Moves both guitars to the left or right. No guitar becomes silent.",
                   "Сдвигает обе гитары влево или вправо. Ни одна гитара не пропадает." } },
        { "lofi", { "Lo-fi sound: narrow band, bits, noise, wobble. Automate the LOFI switch.",
                    "Лоу-фай звук: узкая полоса, биты, шум, плавание тона. Автоматизируйте переключатель LOFI." } },
        { "lim", { "Soft clip and true-peak limiter. Controls the pick transients and sets the maximum level.",
                   "Мягкий клиппер и true-peak лимитер. Контролирует атаку медиатора и задаёт максимальный уровень." } },
        { "ag", { "Sets the output loudness equal to the input loudness. Use it for a fair A/B comparison.",
                  "Выравнивает громкость выхода по громкости входа. Используйте для честного сравнения A/B." } },

        { "minimum", { "Minimum phase for live play. No lookahead.", "Минимальная фаза для игры вживую. Без упреждения." } },
        { "linear", { "Linear phase for mixing. Adds 5120 samples of latency.", "Линейная фаза для сведения. Добавляет задержку 5120 сэмплов." } },
        { "eqos", { "Select the EQ processing rate. Higher rates reduce frequency warping.", "Частота обработки EQ. Чем выше, тем меньше искажение частотной шкалы." } },
        // ---- Bus EQ
        { "eq_b_freq", { "Sets the frequency of the selected band in Hz.", "Задаёт частоту выбранной полосы в герцах." } },
        { "eq_b_gain", { "Boost or cut in 1 dB steps.", "Подъём или срез с шагом 1 дБ." } },
        { "eq_b_q", { "Q in tenths. 8 means Q = 0.8. Increase Q for a narrower bell.", "Добротность в десятых долях. 8 означает Q = 0,8. Чем выше Q, тем уже колокол." } },
        { "eq_hp", { "Cuts frequencies below this value after the four bands.", "Ослабляет низкие частоты после эквализации." } },
        { "eq_lp", { "Cuts frequencies above this value after the four bands.", "Ослабляет высокие частоты после эквализации." } },
        { "eq_out", { "Output trim in 1 dB steps after both cuts.", "Уровень выхода EQ после обоих срезов с шагом 1 дБ." } },
        { "band", { "Selects the EQ band for the FREQ, GAIN and Q knobs.", "Выбирает полосу эквалайзера для ручек FREQ, GAIN и Q." } },
        { "tgt0", { "Edit four bands for both channels. Mid and Side settings stay active.", "Четыре полосы для обоих каналов. Настройки Mid и Side продолжают действовать." } },
        { "tgt1", { "Edit the four Mid bands for the sum of the channels.", "Четыре полосы Mid обрабатывают только сумму каналов." } },
        { "tgt2", { "Edit the four Side bands for the difference between channels.", "Четыре полосы Side обрабатывают только разность каналов." } },
        { "slope0", { "Both cuts use 12 dB per octave.", "Крутизна обоих срезов 12 дБ на октаву." } },
        { "slope1", { "Both cuts use 18 dB per octave.", "Крутизна обоих срезов 18 дБ на октаву." } },
        { "eqgraph", { "Drag a node: frequency and gain. Mouse wheel: Q. Double-click: gain 0 dB.",
                       "Тяните точку: частота и усиление. Колесо мыши: Q. Двойной клик: усиление 0 дБ." } },

        // ---- Bus Compressor
        { "compscope", { "Low band, last 3 s. IN and OUT before MAKEUP. GR shows gain reduction.",
                         "Низ за 3 с. IN — вход, OUT — после сжатия до MAKEUP. GR — снижение усиления." } },
        { "comp_split", { "Compresses the lows below this frequency. Raise it to include more low mids.", "Сжимает частоты ниже SPLIT. Чем выше SPLIT, тем шире полоса сжатия." } },
        { "comp_thresh", { "The compressor starts above this level.", "Компрессор начинает работать выше этого уровня." } },
        { "comp_ratio", { "Amount of compression. 1:1 = none.", "Степень сжатия. 1:1 = нет сжатия." } },
        { "comp_attack", { "How fast the gain decreases above the threshold.", "Как быстро уменьшается усиление при превышении порога." } },
        { "comp_release", { "How fast the gain recovers after compression.", "Как быстро восстанавливается усиление после сжатия." } },
        { "comp_sc", { "Below this frequency, bass triggers less compression. The filter leaves the audio intact.", "Компрессор слабее реагирует на бас ниже этой частоты. Бас остаётся в звуке." } },
        { "comp_link", { "100% = same gain reduction in left and right.", "100% = одинаковое снижение усиления слева и справа." } },
        { "comp_makeup", { "Adds gain to the low band.", "Добавляет усиление низкой полосе." } },
        { "compgr", { "Gain reduction of the low band.", "Снижение усиления низкой полосы." } },

        // ---- Wider
        { "wide_width", { "Stereo width. 0% = mono, 100% = no change.", "Стерео-ширина. 0% = моно, 100% = без изменений." } },
        { "wide_air", { "Adds width to the high frequencies.", "Добавляет ширину на высоких частотах." } },
        { "wide_cut", { "Attenuates low frequencies in Side.", "Ослабляет низкие частоты в канале Side." } },
        { "corr", { "Stereo correlation. Keep the indicator above the center line.", "Стерео-корреляция. Держите индикатор выше центральной линии." } },

        // ---- Mono-Maker
        { "mono_freq", { "Sets the crossover for LOW WIDTH.", "Задаёт частоту раздела для LOW WIDTH." } },
        { "mono_width", { "Width below FREQ. 0% = full mono.", "Ширина ниже FREQ. 0% = полное моно." } },

        // ---- True Stereo Pan
        { "pan_pan", { "Moves both guitars to the left or right.", "Сдвигает обе гитары влево или вправо." } },
        { "pan_spread", { "Distance between the guitars. 0% = mono.", "Расстояние между гитарами. 0% = моно." } },

        // ---- Lofi
        { "lofisw", { "Turns the lo-fi sound on or off. Automate it in the song.", "Включает или выключает лоу-фай звук. Автоматизируйте его в песне." } },
        { "lofi_mix", { "Mix of lo-fi and original sound.", "Смесь лоу-фай и исходного звука." } },
        { "lofi_tone", { "Center of the band. Low = dark \"telephone\" sound.", "Центр полосы. Мало = тёмный «телефонный» звук." } },
        { "lofi_bits", { "Bit depth. Fewer bits = more digital noise.", "Разрядность. Меньше бит = больше цифрового шума." } },
        { "lofi_rate", { "Sample rate. Low = metallic aliasing.", "Частота дискретизации. Мало = металлический алиасинг." } },
        { "lofi_noise", { "Hiss and vinyl crackle.", "Шипение и треск винила." } },
        { "noisegate", { "Fades the noise when the audio input falls silent.", "Плавно убирает шум, когда затихает входной сигнал." } },
        { "lofi_wobble", { "Slow pitch drift (tape wobble).", "Медленное плавание тона (детонация плёнки)." } },
        { "lofi_drive", { "Soft saturation. The level is compensated.", "Мягкая сатурация. Уровень компенсируется." } },

        // ---- Bus Limiter
        { "lim_gain", { "Input gain. More gain = louder and more limiting.", "Входное усиление. Больше = громче и сильнее лимитирование." } },
        { "lim_clip", { "Rounds the peaks before the limiter.", "Скругляет пики перед лимитером." } },
        { "lim_ceiling", { "Ceiling from −12 to 0 dB in 0.10 dB steps. LIVE can exceed it between samples.", "Потолок от −12 до 0 дБ с шагом 0,10 дБ. В LIVE межсэмпловые пики могут быть выше." } },
        { "lim_release", { "Base release time.", "Базовое время восстановления." } },
        { "lim_adapt", { "Slower release on long gain reduction. Prevents low-end distortion.",
                         "Медленнее восстановление при долгом сжатии. Предотвращает искажения низа." } },
        { "lim_out", { "Output after limiting from −12 to 0 dB in 0.10 dB steps.", "Выход после лимитера от −12 до 0 дБ с шагом 0,10 дБ." } },
        { "look0", { "Disables limiter lookahead for live play.", "Отключает упреждение лимитера для игры вживую." } },
        { "look1", { "Adds 1.5 ms of lookahead for peak control.", "Упреждение 1,5 мс для контроля пиков." } },
        { "look2", { "Adds 5 ms of lookahead for mixing.", "Упреждение 5 мс для сведения." } },
        { "os0", { "4x oversampling. Low CPU load.", "Оверсэмплинг 4×. Малая нагрузка на процессор." } },
        { "os1", { "8x oversampling. More accurate peaks.", "Оверсэмплинг 8×. Более точные пики." } },
        { "os2", { "16x oversampling. The most accurate. The highest CPU load.", "Оверсэмплинг 16×. Самый точный. Самая большая нагрузка на процессор." } },
        { "limscope", { "Gray: input. Pink: output. Dark line: gain reduction. Dashed lines: ceiling.",
                        "Серое: вход. Розовое: выход. Тёмная линия: снижение усиления. Пунктир: потолок." } },
        { "limmeters", { "Input level, gain reduction, output level.", "Входной уровень, снижение усиления, выходной уровень." } },

        // ---- Auto-Gain
        { "ag_speed", { "Seconds of active audio for one measurement.", "Длительность замера в секундах. Паузы не учитываются." } },
        { "ag_range", { "Maximum gain correction (up and down).", "Максимальная коррекция усиления (вверх и вниз)." } },
        { "ag_trim", { "Offset after the matching. 0 dB adds no offset.", "Сдвиг после выравнивания. 0 дБ — без смещения." } },
        { "lufs", { "Measures the loudness as the ear hears it (K-weighting). Best for matching by ear.",
                    "Измеряет громкость так, как слышит ухо (K-взвешивание). Лучше всего для выравнивания на слух." } },
        { "rms", { "Measures signal energy without frequency weighting.", "Измеряет энергию сигнала без частотного взвешивания." } },
        { "ag_auto", { "Measure once and lock the correction. Resets TRIM. Press again to remeasure.",
                       "Один замер с фиксацией поправки. Сбрасывает TRIM. Нажмите снова для нового замера." } },
        { "agmeter", { "Gain correction. Left reduces gain. Right increases gain.", "Коррекция усиления. Влево — тише, вправо — громче." } },

        // ---- Common and header
        { "power", { "Turns the module on or off.", "Включает или выключает модуль." } },
        { "prev", { "Loads the previous preset.", "Загружает предыдущий пресет." } },
        { "next", { "Loads the next preset.", "Загружает следующий пресет." } },
        { "pname", { "Opens the preset list.", "Открывает список пресетов." } },
        { "save", { "Saves the settings as a user preset.", "Сохраняет настройки как пользовательский пресет." } },
        { "rename", { "Gives a new name to the user preset.", "Даёт пользовательскому пресету новое имя." } },
        { "del", { "Deletes the user preset. The file goes to the Recycle Bin.", "Удаляет пользовательский пресет. Файл попадает в Корзину." } },
        { "folder", { "Opens the user preset folder.", "Открывает папку пользовательских пресетов." } },
        { "ru", { "Hint language: Russian.", "Язык подсказок: русский." } },
        { "en", { "Hint language: English.", "Язык подсказок: английский." } },
        { "upd", { "Checks for a new version on GitHub.", "Проверяет новую версию на GitHub." } },
        { "z100", { "Window scale 100 %.", "Масштаб окна 100 %." } },
        { "z125", { "Window scale 125 %.", "Масштаб окна 125 %." } },
        { "latency", { "Latency that the plugin reports to the DAW. 0 = no latency.", "Задержка, которую плагин сообщает DAW. 0 = задержки нет." } },
    };
    return t;
}

const juce::Identifier kHintKey ("pgHintKey"), kHintLabel ("pgHintLabel");
} // namespace

juce::String hintText (const juce::String& key, Lang lang)
{
    const auto& t = table();
    auto it = t.find (key);
    if (it == t.end())
        return {};
    return juce::String::fromUTF8 (lang == Lang::Ru ? it->second.ru : it->second.en);
}

juce::String idleHint (Lang lang)
{
    return lang == Lang::Ru ? juce::String::fromUTF8 ("Наведите курсор на модуль или ручку, чтобы увидеть описание.")
                            : juce::String ("Move the mouse over a module or a knob to see the description.");
}

juce::String hintKeyForParam (const juce::String& paramId)
{
    if (paramId.startsWith ("eq_b") && paramId.length() > 5 && juce::CharacterFunctions::isDigit (paramId[4]))
        return "eq_b" + paramId.substring (paramId.lastIndexOfChar ('_')); // eq_b1_freq -> eq_b_freq
    return paramId;
}

void setHint (juce::Component& c, const juce::String& key, const juce::String& label)
{
    c.getProperties().set (kHintKey, key);
    c.getProperties().set (kHintLabel, label);
}

bool getFixedHint (const juce::Component& c, juce::String& key, juce::String& label)
{
    if (! c.getProperties().contains (kHintKey))
        return false;
    key = c.getProperties()[kHintKey].toString();
    label = c.getProperties()[kHintLabel].toString();
    return true;
}
} // namespace pg::ui
