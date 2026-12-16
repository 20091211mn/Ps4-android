# RepoView — مستعرض GitHub للبلايستيشن 4

تطبيق PS4 حقيقي (ملف PKG) لتصفح GitHub بيد التحكم. تطبيق غير رسمي، ويحتاج جهاز يقبل تثبيت تطبيقات homebrew.

## شن يدير
- يفتح حساب أي مستخدم ويعرض مستودعاته.
- يفتح أي مستودع: الوصف، والنجوم، والملفات والمجلدات.
- يقرأ الـ README بتنسيق (عناوين، قوائم، كود)، والعربي يطلع من اليمين.
- يعرض الكود بأرقام الأسطر.
- بحث في كل GitHub، وقائمة "الأكثر نجوماً".
- يحفظ آخر 8 حاجات فتحتها.
- **تسجيل دخول حقيقي** بحساب GitHub (كود على الشاشة تدخله من جوالك). أي تعديل تديره هنا يبان في تطبيق الأندرويد والعكس، لأن الحساب نفسه.
- **مستودعاتي** (حتى الخاصة)، **Issues** (عرض، جديد، رد، قفل/فتح)، **Actions** (الحالة، الخطوات، إعادة التشغيل)، و**تعديل الملفات** مع commit.

## الأزرار
| الزر | الوظيفة |
|---|---|
| X | فتح / اختيار |
| O | رجوع |
| △ | README (داخل مستودع) / الرئيسية |
| □ | الكتابة (في الرئيسية) / إعادة التحميل |
| L1 / R1 | صفحة لفوق / لتحت |
| L2 / R2 | أول / آخر القائمة |
| OPTIONS | الرئيسية |
| △ داخل ملف | تعديل (لازم تسجيل دخول) |
| داخل التعديل | X سطر، □ سطر جديد، R2 مسح سطر، OPTIONS حفظ، O خروج |
| Issue | X رد، △ قفل/فتح |
| Actions | △ إعادة تشغيل |

## التنزيل
كل ما يتحدث `main`، GitHub Actions يبني `RepoView.pkg` ويحطه في **Releases → latest**.

## تفعيل تسجيل الدخول (مرة وحدة)
1. GitHub ← Settings ← Developer settings ← **OAuth Apps** ← New OAuth App (أي اسم، الرابط أي حاجة).
2. فعّل **Enable Device Flow** واحفظ، وانسخ **Client ID** (مش سري).
3. في المستودع: Settings ← Secrets and variables ← Actions ← **Variables** ← اسمه `GH_CLIENT_ID` والقيمة الـ Client ID. وبعدها شغّل البناء من جديد.
   (أو حط الـ ID في ملف `/data/repoview/client_id.txt` على الجهاز.)
4. في التطبيق: الرئيسية ← تسجيل الدخول، وادخل الكود اللي يظهر في github.com/login/device.

التوكن يتحفظ على الجهاز. ملاحظة أمان: نظام الاتصال الآمن في بعض نسخ PS4 يرفض شهادة GitHub، فالتطبيق يكمل بدون التحقق منها ويعرض تنبيه على شاشة تسجيل الدخول. استعمل شبكة بيتك فقط، وتقدر تلغي التوكن في أي وقت من GitHub ← Settings ← Applications.

### لو كود تسجيل الدخول ما اشتغلش (بعض أجهزة PS4 ما تتصل بـ github.com)
استعمل **توكن شخصي**: GitHub ← Settings ← Developer settings ← Personal access tokens ← Tokens (classic) ← Generate، وعلّم `repo` و`workflow`. بعدها في التطبيق: الرئيسية ← **تسجيل الدخول بتوكن** واكتبه بلوحة المفاتيح (حروف كبيرة بـ L1). يشتغل عبر api.github.com فقط. تقدر تلغيه من نفس الصفحة في أي وقت.

## حد الطلبات (توكن اختياري)
GitHub يسمح بـ 60 طلب في الساعة بدون حساب. باش توصل لـ 5000:
1. اعمل توكن **للقراءة فقط** (fine-grained، بدون أي صلاحيات) من إعدادات GitHub.
2. حطه في ملف `/data/repoview/token.txt` على الجهاز (عن طريق FTP).

التوكن ما ينبعتش أبداً على اتصال ما تم التحقق من شهادته.

## ملفات على الجهاز
`/data/repoview/` فيه `history.txt` و`query.txt` و`log.txt` (سجل للأخطاء، مفيد لو صار مشكل).

## للمطورين
- `src/app.h`: منطق التطبيق والرسم (مستقل عن المنصة).
- `src/main_ps4.cpp`: كرت الشاشة (Piglet) ويد التحكم والإنترنت (sceHttp).
- `src/host.cpp`: اختبار على الكمبيوتر يطلع لقطات شاشة بدون بلايستيشن.
- `tools/make-font.py`: يولّد الخط `src/font_gen.h` (DejaVu).
- طريقة الرسم وتهيئة يد التحكم مأخوذة من مشروع [war](https://github.com/20091211mn/war).

## v2.1
- صفحة رئيسية بشكل GitHub: بطاقة الحساب (repos / followers / following)، شريط بحث، MY WORK (Issues المسندة لك، Repositories، Starred، Notifications)، EXPLORE، RECENT.
- فحص التحديثات: يظهر بانر أخضر على الرئيسية إذا فيه build أحدث في Releases.

- Pull requests: من صفحة الريبو اضغط R1 (مفتوحة/مقفولة بالمثلث). يفتح PR كنقاش (تعليقات + قفل).

- Star / Watch / Fork: صفوف تحت README في صفحة الريبو (تحتاج تسجيل دخول).
- New repository: من الرئيسية (MY WORK) تكتب الاسم ويتعمل مستودع عام مع README.

- Branches: صف Branch تحت README يبدّل الفرع (التصفح والتعديل على الفرع المختار).
- Commits: قائمة + تفاصيل الـ commit مع الـ diff.
- Search code (يحتاج تسجيل دخول) و Download ZIP (يحفظ في /data/repoview/، الحد 40 ميغا) في آخر قائمة الملفات.

## Settings
من الرئيسية (ACCOUNT > Settings) بنفس ترتيب إعدادات GitHub: Public profile (تعديل الاسم والنبذة والشركة والموقع والرابط)، Account، Appearance، Notifications (Inbox + Mark all as read)، Billing and plans، Emails، Password and authentication، SSH and GPG keys، Organizations، Repositories، Developer settings (تغيير/حذف التوكن)، About، Sign out. أشياء مثل تغيير كلمة السر والدفع وإضافة المفاتيح تتم من github.com.
