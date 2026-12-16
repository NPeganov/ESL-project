# C4-модель

Исходник диаграмм: [workspace.dsl](workspace.dsl). Формат — Structurizr DSL, текстовое представление модели C4.

## Представления

| C4 view | Что показывает |
|---|---|
| System Context | Прошивка как система, оператор и USB host |
| Container | Один firmware image и внешние host applications |
| Component | Все значимые модули прошивки и их зависимости |
| Component: application | main, HSV Picker, state, CLI, parser, collection |
| Component: USB | Terminal internals, USB Port и USB Logger |
| Component: input-leds | Button chain, LED control, color, PWM и services |
| Component: storage | Flash Storage facade и внутренние компоненты |
| Deployment | USB host, PCA10059 board, nRF52840 MCU и внутренняя Flash |

## Уровень детализации

Компонентом считается модуль с отдельной ответственностью и интерфейсом. Внутренние файлы, которые не образуют самостоятельную архитектурную границу, сгруппированы внутри соответствующего компонента или описаны в Markdown.

Связи подписаны интерфейсами и механизмами взаимодействия: вызовы публичных C API, callback, USB CDC ACM, app_timer и NVMC. Стрелка показывает направление инициирования взаимодействия, а не обязательно направление потока данных.

## Просмотр в VS Code

Рекомендуемое расширение Marketplace: **C4 Architecture As A Code** (`vimpelcom.c4-varp`). Оно поддерживает Structurizr DSL, валидацию и preview диаграмм в редакторе. Страница: https://marketplace.visualstudio.com/items?itemName=vimpelcom.c4-varp

Откройте `docs/architecture/workspace.dsl` в VS Code и используйте CodeLens для просмотра соответствующего view. Для этого расширения preview и экспорт поддерживаются самим плагином; это не означает, что исходная DSL-модель заменяется экспортированной картинкой.

Официальная спецификация языка: https://docs.structurizr.com/dsl
