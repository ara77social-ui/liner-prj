# راهنمای فارسی تنظیمات گرافیکی، فریم‌جن، متریال‌ها و توسعه موازی با ایجنت‌ها

این راهنما خلاصه سه سند فنی جدید (`09_DETERMINISTIC_GRAPHICS_PROFILES.md`، `10_PARALLEL_AGENT_ROADMAP.md` و `11_NEXTGEN_MATERIALS_UPSCALING_FRAMEGEN.md`) است که بر اساس **تست واقعی فاز ۱ روی گوشی `CPH2747` (`Mali-G615 MC6`، اندروید ۱۶، Vulkan 1.3.247)** تنظیم شده‌اند.

---

## ۱. حالت‌های گرافیکی قطعی + آپ‌اسکیل و فریم‌جن

در `engine/rhi_vulkan/graphics_profile.h` تنظیمات به صورت قطعی (بدون آزمون و خطا) تعریف شده‌اند:

1. **`Balanced60` (پیش‌فرض پیشنهادی و بدون داغ شدن):**
   - قفل فریم‌ریت روی `60 FPS` با `VK_PRESENT_MODE_FIFO_KHR`
   - **Dynamic Resolution Scaling (DRS)** هوشمند بین `0.62x` تا `0.85x` (پیش‌فرض `0.75x`) بر اساس زمان واقعی GPU
   - آپ‌اسکیل فضایی **GSR / FSR1** در FP16 (بدون Ghosting روی چرخ‌ها)
   - `Hardware VRS` در لبه‌های تصویر + `GPU Occlusion Culling`
   - گزینه اختیاری **فریم‌جن (`MotionVector60to120`)** که فریم میانی را با بردار حرکت می‌سازد (ولی HUD و سرعت‌سنج را بعد از فریم‌جن و با رزولوشن کامل رندر می‌کند تا تار نشوند)
2. **`Competitive120` (حالت مسابقه‌ای ۱۲۰ هرتز با کمترین تاخیر):**
   - `120 FPS` واقعی با `FIFO` و `0.67x` + `GSR / FSR1` + `VRS` تهاجمی (فریم‌جن خاموش برای کمترین Latency)
3. **`UltraShowcase` (نهایت کیفیت بصری / پرچم‌دار):**
   - `0.85x` + آپ‌اسکیل تمپورال **Arm ASR / FSR2-style** + سایه `3 Cascade (2048px)` + `VK_KHR_ray_query` فقط روی بدنه ماشین و آسفالت خیس

---

## ۲. تکنیک‌های افزایش فریم‌ریت، متریال‌ها و Post-Processing

* **تکنیک‌های افزایش FPS:** G-Buffer ۱۶۰ بیتی روی `Tile Memory` (صفر مصرف رم اصلی)، `Hardware VRS` متناسب با سرعت خودرو، `GPU Compute Occlusion Culling` با `vkCmdDrawIndexedIndirectCount`، ترتیب رسم جلو-به-عقب (`Early-Z`)، محاسبات `FP16`، به‌روزرسانی چرخشی Cubemap و سایه، `LOD/HLOD` و محافظ حرارتی `AThermalManager`.
* **متریال‌های پیشرفته:** رنگ خودروی دو-لایه (`Clearcoat + Metallic Flake`)، آسفالت خیس با چاله‌های آب و امواج باران، دیسک ترمز داغ و درخشان هنگام ترمزگیری، شیشه فرسنل با برف‌پاک‌کن، فیبرکربن، و رد لاستیک.
* **Post-Processing (< ۱.۸ میلی‌ثانیه):** Bloom پنج‌مرحله‌ای Kawase، تطبیق نور خودکار (Auto-Exposure)، Motion Blur سرعت، Lens Flare چراغ‌ها، ACES Filmic Tonemap و Color Grading LUT سه‌بعدی/نواری.

---

## ۳. توسعه موازی انجین و گیم با ایجنت‌ها (Wave 0 تا Wave 4)

* **موج ۰ (پیشنیاز — ۱ ایجنت ادغام‌کننده):** تقسیم `CMakeLists.txt` ریشه به ماژول‌های مجزا، تعریف رابط `IGameApp` و انتقال ورودی لمسی به `FrameInputSnapshot`، حذف فایل‌های قالب وب اضافی.
* **موج ۱ (۳ ایجنت هم‌زمان):** `Agent A` (Core + RHI + RenderPass سه‌مرحله‌ای TBDR)، `Agent B` (شیدرهای PBR/Clearcoat + ACES/GSR)، `Agent C` (لودر `fastgltf` + `KTX2/ASTC` و مدل ماشین).
* **موج ۲ (۳ ایجنت هم‌زمان — انجین آماده ساخت بازی می‌شود):** `Agent D` (فیزیک ۱۲۰ هرتز Jolt و ماشین)، `Agent E` (ورودی لمسی، دوربین، HUD/Debug Telemetry و صدای `miniaudio`)، `Agent B` (Bloom، Auto-Exposure، CSM و پیست تست).
* **موج ۳ (۳ ایجنت هم‌زمان):** آب‌وهوای پویا و باران + استریمینگ جهان‌باز ۲۵۶ متری + نقشه ۴×۴ کیلومتری.
* **موج ۴ (۲ ایجنت هم‌زمان):** فریم‌جن (`MotionVector60to120`)، آپ‌اسکیل تمپورال `Arm ASR`، `VRS` سرعتی، `Ray Query` و منوی تنظیمات + محافظ حرارتی.
