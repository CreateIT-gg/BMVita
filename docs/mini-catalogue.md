# MINI in Garage

For a US 2019 Cooper S Clubman, choose **MINI → F54 → Cooper S → 2019**. Pick **Cooper S ALL4** if the car has all-wheel drive. Those two variants save separate dashboards. Changing the year keeps the same model's dashboard.

## Which Clubman?

The F54 includes both versions of the second-generation Clubman. The [US launch](https://www.press.bmwgroup.com/usa/article/detail/T0235926EN_US/mini-usa-announces-us-market-pricing-for-new-mini-clubman?language=en_US) was for model year 2016. The [2019 US guide](https://minimedia.iconicweb.com/mediasite/attachments/2019_MINI_Clubman_Retail_pricing_Guide.pdf#page=1) covers the early car. [MINI USA dates the facelift to model year 2020](https://www.press.bmwgroup.com/usa/article/detail/T0309374EN_US/model-year-2021-mini-lineup-pricing-and-equipment-updates?language=en_US). A 2019 registration elsewhere can already be the [refreshed model](https://www.press.bmwgroup.com/united-kingdom/article/detail/T0294674EN_GB/the-new-mini-clubman). [Oxford built the last F54 in February 2024](https://www.press.bmwgroup.com/ireland/article/detail/T0439584EN/the-split-doors-close-on-an-icon%3A-farewell-mini-clubman).

### Shift light

For 2016–2019 F54 Cooper S and Cooper S ALL4, `Vehicle::referenceRpm` uses **6,500 rpm** as a tachometer reference. See the [2019 US dashboard, photo 26](https://carsandbids.com/auctions/K1xZnm2M/2019-mini-cooper-s-clubman), the [189 hp Clubman S road test](https://www.caranddriver.com/reviews/a15102642/2016-mini-cooper-clubman-first-drive-review/) and a [2017 S ALL4 instrument description](https://bringatrailer.com/listing/2017-mini-cooper-s-5/). The [2019 US manual, p. 136](https://www.miniusa.com/content/dam/mini/PDF/archiveownermanuals/MY19/2019_MINI_Clubman.pdf#page=136) describes fuel reduction in the red zone without specifying an exact ECU cutoff.

Check the reference against the car's own tachometer and tune before using it, especially outside the US. The app does not read the limiter calibration. A zero in [the catalogue](../src/mini.inc) means no single factory limit was verified across the row's entire range. Peak power rpm is unsuitable for setting this warning.

## Selection windows

The 57 choices cover eight [F chassis codes](https://www.motoringfile.com/2026/06/22/every-mini-cooper-has-a-code-heres-what-it-reveals/). Years combine production and model years across markets. Individual variants have narrower windows. The list groups cosmetic packages and facelifts by powertrain badge. It does not validate a VIN or guarantee live data from a specific ECU.

| Code | Body | Years | Choices | Model references |
| --- | --- | --- | ---: | --- |
| F54 | Clubman | 2015–24 | 10 | [Range and ALL4](https://www.press.bmwgroup.com/global/article/detail/T0252423EN/specifications-of-the-mini-clubman-valid-from-march-2016), [John Cooper Works](https://www.press.bmwgroup.com/global/article/detail/T0266575EN/the-new-mini-john-cooper-works-clubman?language=en) |
| F55 | Five-door | 2014–24 | 7 | [Launch engines](https://www.press.bmwgroup.com/global/article/detail/T0193028EN/the-new-mini-5-door?language=en), [One First](https://www.press.bmwgroup.com/global/article/detail/T0201043EN/take-the-wheel%3A-the-new-mini-one-first-5-door?language=en) |
| F56 | Three-door | 2014–24 | 10 | [Engine range](https://www.press.bmwgroup.com/global/article/detail/T0182193EN/more-driving-fun-more-variety%3A-the-new-mini-with-additional-engine-variants?language=en), [GP](https://www.press.bmwgroup.com/usa/article/detail/T0302824EN_US/the-new-mini-john-cooper-works-gp), [SE](https://www.press.bmwgroup.com/global/article/detail/T0298292EN/the-new-mini-cooper-se) |
| F57 | Convertible | 2016–24 | 7 | [Launch range](https://www.press.bmwgroup.com/global/article/detail/T0252649EN/specifications-of-the-mini-convertible-valid-from-march-2016), [2023 SE](https://www.press.bmwgroup.com/global/article/detail/T0408541EN/zero-emission-open-air-driving-fun%3A-the-first-all-electric-mini-cooper-se-convertible?language=en) |
| F60 | Countryman | 2017–24 | 12 | [2017 range](https://www.press.bmwgroup.com/global/article/detail/T0270526EN/specifications-of-the-new-mini-countryman-valid-from-may-2017), [US 2024 range](https://www.press.bmwgroup.com/usa/article/detail/T0409118EN_US/model-year-2024-mini-lineup-pricing-and-equipment-updates?language=en_US) |
| F65 | Five-door | 2024–27 | 3 | [Global](https://www.press.bmwgroup.com/ireland/article/attachment/T0443072EN/617875), [US](https://www.miniusa.com/model/4-door/specs.html) |
| F66 | Three-door | 2024–27 | 4 | [Cooper C and S](https://www.press.bmwgroup.com/africa-dom-easteurope/article/detail/T0439416EN/the-new-mini-cooper-with-petrol-engine%3A-the-new-mini-cooper-c-and-the-new-mini-cooper-s?language=en) |
| F67 | Convertible | 2024–27 | 4 | [Convertible](https://www.press.bmwgroup.com/united-kingdom/article/detail/T0445453EN_GB/the-new-mini-cooper-convertible), [F66 and F67 JCW](https://www.press.bmwgroup.com/global/article/detail/T0445732EN/high-performance-with-motorsport-dna%3A-the-new-mini-john-cooper-works-and-the-new-mini-john-cooper-works-convertible?language=en) |

The [Japanese range](https://www.mini.jp/content/dam/MINI/marketJP/mini_jp/home/catalog/MINI_F55_F56_PF_013_230628_web.pdf.asset.1688029341339.pdf#page=10) retained some diesels longer than [Germany](https://assets.adac.de/Autodatenbank/GWInfo/gw0377-mini-mini-2014-2024-diesel-bericht.pdf#page=3). For F65–F67, 2027 is the [current US catalogue horizon](https://www.miniusa.com/model.html). Production end dates remain open.

F56 and F57 Cooper SE are battery electric and have no combustion-engine tachometer. The F60 Cooper SE ALL4 is a plug-in hybrid whose petrol engine may be off while moving.
