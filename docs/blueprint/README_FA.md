# راهنمای فارسی بسته مستندات پروژه Horizon-M

این فایل ZIP شامل کل نقشه راه فنی، معماری انجین اختصاصی C++20، طراحی رندرر **Mobile Deferred (مبتنی بر Vulkan 1.3 و TBDR)**، سیستم جهان‌باز و آب‌وهوای پویا (الهام‌گرفته از Forza Horizon 5)، استراتژی Assetهای رایگان و هوش مصنوعی، و فایل ساخت خودکار APK با **GitHub Actions** است.

## محتویات فایل ZIP
1. `00_README_OVERVIEW.md` — چشم‌انداز پروژه، اولویت‌ها (حداکثر سرعت اجرا بدون محدودیت حجم) و قوانین کاری AI Studio.
2. `01_ENGINE_ARCHITECTURE.md` — معماری انجین ماژولار C++20 (Vulkan + Jolt Physics + EnTT + fastgltf + miniaudio) و ساختار پوشه‌ها.
3. `02_MOBILE_DEFERRED_RENDERER.md` — طراحی دقیق رندرر Mobile Deferred با Subpassهای Vulkan برای حفظ G-Buffer در حافظه کش تراشه موبایل (Tile Memory) و لایه‌های ارتقای گرافیکی (GSR، VRS، Ray Tracing).
4. `03_OPEN_WORLD_AND_DYNAMIC_WEATHER.md` — استریمینگ جهان‌باز بدون لگ، HLOD، چرخه شب‌وروز و شیدر خیس شدن پویا و چاله‌های آب آسفالت.
5. `04_VEHICLE_PHYSICS_AND_GAMEPLAY.md` — فیزیک رانندگی ۱۲۰ هرتز با Jolt Physics و حس رانندگی Simcade.
6. `05_MOBILE_OPTIMIZATION_CHECKLIST.md` — چک‌لیست کامل بهینه‌سازی سخت‌افزاری، ASTC، FP16 و پروفایلینگ روی اندروید روت‌شده.
7. `06_ASSET_PIPELINE_AI_AND_FREE.md` — روش ترکیب Assetهای رایگان باکیفیت (CC0) و ابزارهای هوش مصنوعی + مرحله بهینه‌سازی اجباری.
8. `07_BUILD_AND_CICD_PIPELINE.md` — مسیر بیلد خودکار APK اندروید (`arm64-v8a`) بدون نیاز به ترمینال در AI Studio (از طریق GitHub Actions).
9. `08_ROADMAP_MILESTONES.md` — نقشه راه فازبندی‌شده (فاز ۱ تا ۶) برای جلوگیری از تولید کدهای ناقص توسط هوش مصنوعی.
10. `09_DETERMINISTIC_GRAPHICS_PROFILES.md` — تنظیمات قطعی و بهینه گرافیکی (بدون آزمون و خطا) بر اساس تست واقعی روی `Mali-G615 MC6` و بودجه ۱۶۰ بیتی Tile Memory.
11. `10_PARALLEL_AGENT_ROADMAP.md` — نقشه راه توسعه موازی انجین و گیم با چند ایجنت هم‌زمان (تقسیم پوشه‌ها، قراردادهای داده و موج‌های اجرا).
12. `11_NEXTGEN_MATERIALS_UPSCALING_FRAMEGEN.md` — مشخصات فنی کامل Frame Generation، آپ‌اسکیل (`GSR/FSR1/Arm ASR`)، تکنیک‌های افزایش FPS، متریال‌های خودرویی و Post-Processing.
13. `PARALLEL_AGENTS_GUIDE_FA.md` — راهنمای سریع فارسی برای حالت‌های گرافیکی، فریم‌جن و راه‌اندازی ایجنت‌های موازی.

## نحوه استفاده در AI Studio
1. فایل ZIP را (یا فایل‌های Markdown داخل آن را) در AI Studio آپلود کنید.
2. پرامپت اصلی (Master Prompt) ارائه‌شده در چت را کپی کرده و همراه با فایل ارسال کنید.
3. از AI Studio بخواهید **فقط از فاز ۱ (Phase 1)** شروع کند تا ابتدا یک APK سالم و قابل اجرا روی گوشی بسازید و سپس فاز به فاز جلو بروید.
