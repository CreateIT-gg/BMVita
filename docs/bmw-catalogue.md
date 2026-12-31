# BMW Garage catalogue

[The catalogue](../src/bmw.inc) has 453 selectable BMW model entries across 51 F-code passenger-car chassis. Choose the chassis first, then the engine or drivetrain badge and year. A 2016 340i sedan, 340i Touring and 340i Gran Turismo use F30, F31 and F34 respectively. A 2016 F30 340i xDrive has its own entry.

Year ranges are broad production and sales windows across markets, through 2026 for ongoing models. They can include mid-year changes, gaps and a following model year. Use the actual chassis code and badge to settle overlap. Trim packages, market-specific editions, conversions and every homologation are not individually catalogued. LCI updates generally share a row. The S68-powered F95/F96 facelift uses separate **Competition LCI** entries because a limit from the previous engine would be misleading. The [2024 model announcement](https://newsroom.bmwgroup.com/americas/the-2024-bmw-x5-m-competition-and-x6-m-competition/) covers the transition in 2023.

A Garage entry supplies display metadata. Each ECU and gateway still has to support the live diagnostic requests. The app does not decode a VIN or detect modifications.

## Shift-light sources

There are 34 variants with a published BMW maximum engine speed or redline. A zero in the data means **unverified**. There is no guessed redline based on the tachometer range, the RPM at peak power, a similar engine or a companion trim. BMW's published number is a reference for a stock car. It cannot account for tunes, temperature, gear, reduced stationary limits, individual calibrations or telemetry delay. Use the vehicle's own instruments and follow its manual.

| Chassis and selected model | RPM | BMW source |
| --- | ---: | --- |
| F06 M6 | 7,200 | [M6 Gran Coupe](https://newsroom.bmwgroup.com/americas/introducing-the-all-new-bmw-m6-gran-coupe/) |
| F10 M5 | 7,200 | [Fifth-generation M5](https://newsroom.bmwgroup.com/americas/introducing-the-all-new-5th-generation-bmw-m5) |
| F12 and F13 M6 | 7,200 | [M6 Coupe and Convertible](https://newsroom.bmwgroup.com/global/the-new-bmw-m6-coupe-and-convertible) |
| F80 M3 and F82 M4 | 7,600 | [M3 Sedan and M4 Coupe](https://newsroom.bmwgroup.com/americas/the-all-new-bmw-m3-sedan-and-bmw-m4-coupe) |
| F80 M3 Competition and F82 M4 Competition | 7,600 | [M3 owner's manual](https://www.carmanualsonline.info/bmw-m3-2017-owners-manual/17) and [M4 owner's manual](https://www.carmanualsonline.info/bmw-m4-2017-owners-manual/17), high-performance engine sections |
| F80 M3 CS | 7,600 | [First M3 CS](https://newsroom.bmwgroup.com/americas/the-first-ever-bmw-m3-cs/) |
| F82 M4 CS | 7,600 | [2017 M4 CS press kit, page 4](https://www.press.bmwgroup.com/portugal/article/attachment/T0271362PT/386881#page=4) |
| F82 M4 GTS | 7,600 | [M4 GTS](https://newsroom.bmwgroup.com/emea/the-new-bmw-m4-gts-motorsport-expertise-delivers-the-ultimate-driving-machine) |
| F83 M4 | 7,600 | [M4 Convertible](https://newsroom.bmwgroup.com/americas/the-new-bmw-m4-convertible/) |
| F85 X5 M and F86 X6 M | 6,800 | [BMW X5 M and X6 M owner's manual, high-performance engine](https://manuals.plus/m/d01baa2ecd21918530964911c92bb67a929ecdf552e6c738195e039ffb7ba0b3.pdf#page=182) |
| F87 M2 | 7,000 | [Original M2](https://www.press.bmwgroup.com/united-kingdom/article/detail/T0238509EN_GB/the-new-bmw-m2?language=en_GB) |
| F87 M2 Competition and M2 CS | 7,600 | [M2 Competition](https://www.press.bmwgroup.com/usa/article/attachment/T0280302EN_US/431610#page=3) and [M2 CS](https://newsroom.bmwgroup.com/americas/the-2020-bmw-m2-cs-coupe) |
| F90 M5, M5 Competition and M5 CS | 7,200 | [M5 owner's manual](https://www.carmanualsonline.info/bmw-m5-2021-owners-manual/31) and [M5 CS](https://newsroom.bmwgroup.com/americas/the-new-bmw-m5-cs) |
| F91, F92 and F93 M8, including Competition | 7,200 | [M8 Coupe and Convertible](https://newsroom.bmwgroup.com/americas/the-new-2020-bmw-m8-coupe-and-convertible/) and [M8 Gran Coupe](https://www.press.bmwgroup.com/usa/article/attachment/T0301607EN_US/439714#page=2) |
| F95 X5 M and F96 X6 M including Competition, before the LCI | 7,200 | [2019 X5 M and X6 M press kit, page 3](https://www.press.bmwgroup.com/netherlands/article/attachment/T0301370NL/439084#page=3) and [2021 owner's manual](https://www.carmanualsonline.info/bmw-x5m-2021-owners-manual/32) |
| F97 X3 M and F98 X4 M, including Competition | 7,200 | [X3 M and X4 M](https://newsroom.bmwgroup.com/americas/the-first-ever-2020-bmw-x3-m-and-bmw-x4-m) and [updated Competition variants](https://newsroom.bmwgroup.com/americas/the-new-bmw-x3-m-competition-and-the-new-bmw-x4-m-competition) |

## Chassis and year references

These links map the main model families, trim changes and regional badges used in the picker. The [BMW chassis index](https://www.bmwblog.com/bmw-chassis-codes/) provides a cross-check across generations.

| F codes | Family and references |
| --- | --- |
| 01, 02, 03, 04 | [7 Series and ActiveHybrid](https://www.bmwnews.it/bmw-serie-7-f01-bmw-serie-7-f02-bmw-serie-7-f03-bmw-serie-7-f04/), [BMW approval data for the 2012 update](https://myair-bdr.bmwgroup.com/static/manual/RadReif/downloads/Rad-Reifen/Zulassungsinfo/F01_F02_F03_F04/F01_F02_F03_EURO_ZuLa_ab_07_12.pdf#page=1), [High Security](https://www.press.bmwgroup.com/global/article/detail/T0038019EN/a-new-definition-of-maximum-security%3Athe-new-bmw-7-series-high-security?language=en) |
| 06, 12, 13 | [6 Series](https://www.bmwnews.it/bmw-serie-6-coupe-f13-bmw-serie-6-cabrio-f12-bmw-serie-6-gran-coupe-f06/), [BMW USA 2014 update](https://www.press.bmwgroup.com/usa/article/detail/T0138611EN_US/bmw-6-series-for-model-year-2014?language=en_US), [US final model year](https://www.bmwusa.com/legacy-vehicles/6-series.html) |
| 07, 10, 11, 18 | [5 Series and GT](https://www.bmwnews.it/bmw-serie-5-f10-bmw-serie-5-touring-f11-bmw-serie-5-gran-turismo-f07/), [China long-wheelbase range](https://www.press.bmwgroup.com/global/article/detail/T0079026EN/bmw-at-2010-auto-china-beijing?language=en), [530Le](https://www.press.bmwgroup.com/global/photo/detail/P90170082/bmw-530le-12/2014) |
| 15, 16, 25, 26 | [X5](https://de.wikipedia.org/wiki/BMW_F15), [X6](https://de.wikipedia.org/wiki/BMW_F16), [X3](https://de.wikipedia.org/wiki/BMW_F25), [X4](https://de.wikipedia.org/wiki/BMW_F26), [US model changes](https://www.press.bmwgroup.com/usa/article/detail/T0182709EN_US/model-year-2015-update-information), [Chinese xDrive28i launch](https://auto.people.com.cn/n/2015/0905/c1005-27545317.html) |
| 20, 21, 22, 23 | [1 Series](https://www.press.bmwgroup.com/global/article/detail/T0200199EN/the-new-bmw-1-series-model-range?language=en), [2 Series](https://www.press.bmwgroup.com/global/article/attachment/T0270425EN/401704#page=8), [2017 US badge changes](https://www.press.bmwgroup.com/usa/article/detail/T0261023EN_US/model-year-2017-update-information) |
| 30, 31, 34, 35 | [3 Series Sedan, Touring and GT](https://www.bmwnews.it/bmw-serie-3-f30-bmw-serie-3-touring-f31-bmw-serie-3-gran-turismo-f34/), [China launch](https://www.press.bmwgroup.com/global/article/attachment/T0125879EN/188002/BMW_Bejing_EN_2012.pdf#page=11), [2016 badge updates](https://www.autohome.com.cn/news/201609/893343.html) |
| 32, 33, 36 | [4 Series range](https://www.bmwnews.it/bmw-serie-4-coupe-f32-bmw-serie-4-cabrio-f33-bmw-serie-4-gran-coupe-f36/), [factory specification tables](https://www.bmw.se/content/dam/bmw/marketNORDICS/common/Downloads/Kataloger/BMW_katalog_F36.pdf.asset.1596017555060.pdf#page=20) |
| 39, 48, 49 | [X2](https://de.wikipedia.org/wiki/BMW_F39), [X1](https://de.wikipedia.org/wiki/BMW_F48), [X1 long wheelbase](https://www.press.bmwgroup.com/global/article/detail/T0259383EN/extra-space-extra-x-ness-the-new-bmw-x1-long-wheelbase), [China update](https://www.bmw-brilliance.cn/cn/zh/news/news/2019-10-11.html) |
| 40, 44, 52 | [1 Series hatch](https://de.wikipedia.org/wiki/BMW_F40), [128ti](https://www.press.bmwgroup.com/global/article/detail/T0318069EN/the-new-bmw-128ti), [2 Series Gran Coupe](https://de.wikipedia.org/wiki/BMW_F44), [1 Series Sedan](https://de.wikipedia.org/wiki/BMW_F52) |
| 45, 46 | [Active Tourer](https://de.wikipedia.org/wiki/BMW_F45), [Gran Tourer](https://de.wikipedia.org/wiki/BMW_F46), [225xe production start](https://www.press.bmwgroup.com/deutschland/article/detail/T0243762DE/zweiter-plug-in-hybrid-bmw-aus-leipzig%3A-bmw-startet-serienproduktion-des-2er-active-tourer-225xe) |
| 70, 74, 78 | [1 Series price list](https://www.press.bmwgroup.com/slovenia/article/attachment/T0445789SL/623608#page=1), [2 Series Gran Coupe](https://www.press.bmwgroup.com/deutschland/article/attachment/T0445743DE/627486#page=20), [US trims](https://www.bmwusa.com/vehicles/2-series/bmw-gran-coupe/bmw-2-series-gran-coupe.html), [China 225L](https://www.bmw.com.cn/content/dam/bmw/marketCN/bmw_com_cn/specsheet/F78.pdf.asset.1767521811273.pdf#page=5) |
| 80, 82, 83, 85, 86, 87, 90, 91, 92, 93, 95, 96, 97, 98 | [BMW M history](https://www.bmw-m.com/en/topics/m-heritage.html), [CS production runs](https://www.bmw-m.com/en/topics/magazine-article-pool/cs-modelle-bmw-m.html), [M8 production end](https://www.bmwblog.com/2025/12/18/bmw-8-series-production-ends/), plus the model-specific references above |
