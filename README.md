# RealGram Desktop

Неофициальный клиент Telegram для Windows, основанный на [AyuGram Desktop](https://github.com/AyuGram/AyuGramDesktop) (Radolyn Labs), который, в свою очередь, основан на [Telegram Desktop](https://github.com/telegramdesktop/tdesktop). Лицензия — GPLv3 с исключением для OpenSSL, как у них ([LICENSE](LICENSE), [LEGAL](LEGAL)).

Сейчас это первый этап: название, иконка и темы RealGram. ИИ-ассистент и автопилот канала, которые есть в RealGram для iPhone, ещё не перенесены.

## Что есть

- **От AyuGram:** режим призрака, сохранение удалённых сообщений, история правок, фильтры сообщений, режим стримера и остальное.
- **Восемь тем RealGram:** RealGram, Неон, Аврора, Океан, Закат, Сакура, Лес, Графит. Настройки RealGram ▸ Внешний вид ▸ «Темы RealGram».
- Данные лежат отдельно от Telegram и AyuGram: программы можно держать рядом.
- Сама не обновляется: новые версии скачиваются отсюда.

## Сборка

Собирается на GitHub: Actions ▸ «RealGram for Windows» ▸ Run workflow. Нужны секреты репозитория `TG_API_ID` и `TG_API_HASH` со страницы https://my.telegram.org. Первая сборка библиотек занимает несколько часов, потом они берутся из кэша. Результат — `RealGram.exe` в артефактах.

Код RealGram — в `Telegram/SourceFiles/realgram`.
