import asyncio
import json
from datetime import datetime, timedelta
import aiohttp
from aiohttp import web
from aiogram import Bot, Dispatcher, types
from aiogram.filters import Command
from aiogram.types import InlineKeyboardMarkup, InlineKeyboardButton, BotCommand
from aiogram.fsm.context import FSMContext
from aiogram.fsm.state import StatesGroup, State
from apscheduler.schedulers.asyncio import AsyncIOScheduler
from apscheduler.triggers.cron import CronTrigger

# Налаштування
API_TOKEN = "8004945551:AAFZbzd7ou8m3nqjqp9ENd8BcMIDAA6ax78"
bot = Bot(token=API_TOKEN)
dp = Dispatcher()

# База студентів
students = {
    # КН-22
    "kn22_01": {"name": "1. Алмаєв Олександр Романович", "ip": "http://192.168.1.101/display", "group": "КН-22"},
    "kn22_02": {"name": "2. Бабіюк Артем Сергійович", "ip": "http://192.168.1.102/display", "group": "КН-22"},
    "kn22_03": {"name": "3. Бездольний Кирило Олександрович", "ip": "http://192.168.1.103/display", "group": "КН-22"},
    "kn22_04": {"name": "4. Бєльченко Владислав Володимирович", "ip": "http://192.168.1.104/display", "group": "КН-22"},
    "kn22_05": {"name": "5. Бомко Данило Миколайович", "ip": "http://192.168.1.105/display", "group": "КН-22"},
    "kn22_06": {"name": "6. Буріко Гліб Володимирович", "ip": "http://192.168.1.106/display", "group": "КН-22"},
    "kn22_07": {"name": "7. Вакацієнко Нікіта Ярославович", "ip": "http://192.168.1.107/display", "group": "КН-22"},
    "kn22_08": {"name": "8. Гончарук Олександр Святославович", "ip": "http://10.34.215.42/display", "group": "КН-22"},
    "kn22_09": {"name": "9. Горячківський Кирило Ігорович", "ip": "http://192.168.1.109/display", "group": "КН-22"},
    "kn22_10": {"name": "10. Долинко Антон Станіславович", "ip": "http://192.168.1.110/display", "group": "КН-22"},
    "kn22_11": {"name": "11. Дорошок Олена Олегівна", "ip": "http://192.168.1.111/display", "group": "КН-22"},
    "kn22_12": {"name": "12. Засядьвовк Богдан Дмитрович", "ip": "http://192.168.1.112/display", "group": "КН-22"},
    "kn22_13": {"name": "13. Іванченко Дмитро Андрійович", "ip": "http://192.168.1.113/display", "group": "КН-22"},
    "kn22_14": {"name": "14. Калашник Олександр Володимирович", "ip": "http://192.168.1.114/display", "group": "КН-22"},
    "kn22_15": {"name": "15. Катков Олег Данилович", "ip": "http://192.168.1.115/display", "group": "КН-22"},
    "kn22_16": {"name": "16. Кіхоть Максим Вікторович", "ip": "http://192.168.1.116/display", "group": "КН-22"},
    "kn22_17": {"name": "17. Кічура Максим Григорович", "ip": "http://192.168.1.117/display", "group": "КН-22"},
    "kn22_18": {"name": "18. Кохан Ігор Олександрович", "ip": "http://192.168.1.118/display", "group": "КН-22"},
    "kn22_19": {"name": "19. Криця Олександр Віталійович", "ip": "http://192.168.1.119/display", "group": "КН-22"},
    "kn22_20": {"name": "20. Кузнєцов Микола Олександрович", "ip": "http://192.168.1.120/display", "group": "КН-22"},
    "kn22_21": {"name": "21. Кучер Денис Миколайович", "ip": "http://192.168.1.121/display", "group": "КН-22"},
    "kn22_22": {"name": "22. Лаврентьєв Олексій Сергійович", "ip": "http://192.168.1.122/display", "group": "КН-22"},
    "kn22_23": {"name": "23. Лозінський Олександр Володимирович", "ip": "http://192.168.1.123/display", "group": "КН-22"},
    "kn22_24": {"name": "24. Осадчий Владислав Костянтинович", "ip": "http://192.168.1.124/display", "group": "КН-22"},
    "kn22_25": {"name": "25. Пащенко Данило Віталійович", "ip": "http://192.168.1.125/display", "group": "КН-22"},
    "kn22_26": {"name": "26. Пилипенко Вікторія Сергіївна", "ip": "http://192.168.1.126/display", "group": "КН-22"},
    "kn22_27": {"name": "27. Півненко Олександр Михайлович", "ip": "http://192.168.1.127/display", "group": "КН-22"},
    "kn22_28": {"name": "28. Решетицька Наталія", "ip": "http://192.168.1.128/display", "group": "КН-22"},
    "kn22_29": {"name": "29. Рудь Ігор Вадимович", "ip": "http://192.168.1.129/display", "group": "КН-22"},
    "kn22_30": {"name": "30. Рябовол Всеволод Володимирович", "ip": "http://192.168.1.130/display", "group": "КН-22"},
    "kn22_31": {"name": "31. Скок Кирило Ігорович", "ip": "http://192.168.1.131/display", "group": "КН-22"},
    "kn22_32": {"name": "32. Сурженко Володимир Олександрович", "ip": "http://192.168.1.132/display", "group": "КН-22"},
    "kn22_33": {"name": "33. Теліга Антон Володимирович", "ip": "http://192.168.1.133/display", "group": "КН-22"},
    "kn22_34": {"name": "34. Ткаченко Роман Едуардович", "ip": "http://192.168.1.134/display", "group": "КН-22"},
    "kn22_35": {"name": "35. Фідря Максим Олександрович", "ip": "http://192.168.1.135/display", "group": "КН-22"},
    "kn22_36": {"name": "36. Чабан Олександр Олександрович", "ip": "http://192.168.1.136/display", "group": "КН-22"},
    "kn22_37": {"name": "37. Червоний Єгор Владиславович", "ip": "http://192.168.1.137/display", "group": "КН-22"},
    "kn22_38": {"name": "38. Щиченко Олексій Андрійович", "ip": "http://192.168.1.138/display", "group": "КН-22"},

    # КН-23мб
    "kn23_01": {"name": "1. Балакан Олександр Сергійович", "ip": "http://192.168.2.201/display", "group": "КН-23мб"},
    "kn23_02": {"name": "2. Рябокобила Сергій Олександрович", "ip": "http://192.168.2.202/display", "group": "КН-23мб"},
}

# Мапа груп - список id
groups_map = {}
for sid, info in students.items():
    groups_map.setdefault(info["group"], []).append(sid)

# Порожні групи
for g in ["КІ22-1", "КІ22-2", "КІ23мб", "КБ22-1", "КБ22-2", "КБ23мб"]:
    groups_map.setdefault(g, [])

# Черга повідомлень (для офлайн пристроїв)
pending_messages: dict[str, list[str]] = {}

def queue_message(sid: str, text: str):
    """Додати повідомлення в чергу для пристрою, який офлайн."""
    if sid not in pending_messages:
        pending_messages[sid] = []
    pending_messages[sid].append(text)
    print(f"[Queue] Message queued for {sid}, queue size: {len(pending_messages[sid])}")

# FSM
class ESPStates(StatesGroup):
    waiting_for_text = State()

# Відправка на ESP32
async def send_to_esp32_url(url: str, message: str, timeout: int = 5) -> (bool, str | None):
    try:
        async with aiohttp.ClientSession(timeout=aiohttp.ClientTimeout(total=timeout)) as session:
            async with session.post(url, data=message.encode("utf-8")) as resp:
                if resp.status == 200:
                    return True, None
                return False, f"HTTP {resp.status}"
    except Exception as e:
        return False, str(e)

# Меню
def main_menu():
    return InlineKeyboardMarkup(
        inline_keyboard=[
            [InlineKeyboardButton(text="📌 Про бота", callback_data="about")],
            [InlineKeyboardButton(text="📋 Список груп", callback_data="groups")],
            [InlineKeyboardButton(text="📅 Тип тижня", callback_data="week_type")]
        ]
    )

# START
subscribed_users = set()

@dp.message(Command("start"))
async def cmd_start(message: types.Message):
    chat_id = message.from_user.id
    subscribed_users.add(chat_id)
    await message.answer("Привіт! Я бот куратора. Оберіть дію:", reply_markup=main_menu())

# CALLBACKS
@dp.callback_query(lambda c: c.data == "about")
async def cb_about(query: types.CallbackQuery):
    kb = InlineKeyboardMarkup(inline_keyboard=[
        [InlineKeyboardButton(text="🔙 Назад", callback_data="back_main")]
    ])
    await query.message.edit_text(
        "Бот для куратора — відправка повідомлень на індивідуальний пристрій кожному студенту або групі,перегляд груп, показ типу тижня та нагадування про кураторстьку годину.",
        reply_markup=kb
    )
    await query.answer()

@dp.callback_query(lambda c: c.data == "week_type")
async def cb_week_type(query: types.CallbackQuery):
    # Дата початку семестру (перший тиждень — Чисельник)
    semester_start = datetime(2025, 9, 1)  # змінити на реальну дату початку семестру
    days_passed = (datetime.now() - semester_start).days
    weeks_passed = days_passed // 7
    week_type = "ЧИСЕЛЬНИК" if weeks_passed % 2 == 0 else "ЗНАМЕННИК"

    kb = InlineKeyboardMarkup(inline_keyboard=[
        [InlineKeyboardButton(text="🔙 Назад", callback_data="back_main")]
    ])
    await query.message.edit_text(f"📅 Тип тижня: {week_type}", reply_markup=kb)
    await query.answer()


@dp.callback_query(lambda c: c.data == "list_all")
async def cb_list_all(query: types.CallbackQuery):
    parts = []
    for gname, ids in groups_map.items():
        parts.append(f"{gname}:")
        for sid in ids:
            parts.append(f" {students[sid]['name']} — {students[sid]['ip']}")
        if not ids:
            parts.append("  — Порожньо —")
        parts.append("")
    text = "\n".join(parts)

    # Кнопка назад веде до списку груп
    kb = InlineKeyboardMarkup(inline_keyboard=[
        [InlineKeyboardButton(text="🔙 Назад", callback_data="groups")]
    ])
    await query.message.edit_text(text, reply_markup=kb)
    await query.answer()


@dp.callback_query(lambda c: c.data == "groups")
async def cb_groups(query: types.CallbackQuery):
    # Кнопки для кожної групи
    buttons = [[InlineKeyboardButton(text=g, callback_data=f"group_{g}")] for g in groups_map.keys()]
    # Додаємо кнопку "Всі групи"
    buttons.append([InlineKeyboardButton(text="📝 Всі групи", callback_data="list_all")])
    # Додаємо кнопку назад
    buttons.append([InlineKeyboardButton(text="🔙 Назад", callback_data="back_main")])
    
    kb = InlineKeyboardMarkup(inline_keyboard=buttons)
    await query.message.edit_text("Оберіть групу:", reply_markup=kb)
    await query.answer()


@dp.callback_query(lambda c: c.data.startswith("group_"))
async def cb_group_open(query: types.CallbackQuery):
    g = query.data.replace("group_", "", 1)
    ids = groups_map.get(g, [])
    if not ids:
        kb = InlineKeyboardMarkup(inline_keyboard=[[InlineKeyboardButton(text="🔙 Назад", callback_data="groups")]])
        await query.message.edit_text(f"Група {g} порожня.", reply_markup=kb)
        await query.answer()
        return
    buttons = [[InlineKeyboardButton(text=students[sid]["name"], callback_data=f"student_{sid}")] for sid in ids]
    buttons.append([InlineKeyboardButton(text="📣 Надіслати всій групі", callback_data=f"send_group_{g}")])
    buttons.append([InlineKeyboardButton(text="🔙 Назад", callback_data="groups")])
    kb = InlineKeyboardMarkup(inline_keyboard=buttons)
    await query.message.edit_text(f"Студенти групи {g}:", reply_markup=kb)
    await query.answer()

@dp.callback_query(lambda c: c.data == "send_to_student_menu")
async def cb_send_to_student_menu(query: types.CallbackQuery):
    buttons = []

    # Проходимо по групах
    for gname, ids in groups_map.items():
        if not ids:
            continue  # пропускаємо порожні групи
        # Додаємо заголовок групи як кнопку, яка нічого не робить (callback_data="noop")
        buttons.append([InlineKeyboardButton(text=f"--- {gname} ---", callback_data="noop")])
        # Додаємо студентів цієї групи
        for sid in ids:
            buttons.append([InlineKeyboardButton(text=students[sid]["name"], callback_data=f"student_{sid}")])

    # Додаємо кнопку назад
    buttons.append([InlineKeyboardButton(text="🔙 Назад", callback_data="back_main")])

    kb = InlineKeyboardMarkup(inline_keyboard=buttons)
    await query.message.edit_text("Оберіть студента:", reply_markup=kb)
    await query.answer()


@dp.callback_query(lambda c: c.data.startswith("student_"))
async def cb_student_selected(query: types.CallbackQuery, state: FSMContext):
    sid = query.data.replace("student_", "", 1)
    info = students.get(sid)
    if not info:
        await query.answer("Студента не знайдено", show_alert=True)
        return
    await state.update_data(target_type="student", target_id=sid)
    await state.set_state(ESPStates.waiting_for_text)
    await query.message.answer(f"Введіть текст для студента:\n{info['name']}\nIP: {info['ip']}")
    await query.answer()

@dp.callback_query(lambda c: c.data.startswith("send_group_"))
async def cb_send_group_prepare(query: types.CallbackQuery, state: FSMContext):
    g = query.data.replace("send_group_", "", 1)
    if g not in groups_map:
        await query.answer("Група не знайдена", show_alert=True)
        return
    await state.update_data(target_type="group", target_group=g)
    await state.set_state(ESPStates.waiting_for_text)
    await query.message.answer(f"Введіть текст для групи {g}:")
    await query.answer()

# Обробник тексту FSM
@dp.message(ESPStates.waiting_for_text)
async def cb_process_text(message: types.Message, state: FSMContext):
    data = await state.get_data()
    target_type = data.get("target_type")
    text = message.text or ""
    result_summary = ""

    if target_type == "student":
        sid = data.get("target_id")
        info = students.get(sid)
        if not info:
            await message.answer("❌ Студент не знайдений.")
            await state.clear()
            return
        ok, err = await send_to_esp32_url(info["ip"], text)
        if ok:
            result_summary = f"✅ Повідомлення надіслано - {info['name']}"
        else:
            queue_message(sid, text)
            result_summary = f"⏳ Пристрій офлайн — повідомлення в черзі - {info['name']}"

    elif target_type == "group":
        g = data.get("target_group")
        sids = groups_map.get(g, [])
        results = []
        for sid in sids:
            info = students[sid]
            ok, err = await send_to_esp32_url(info["ip"], text)
            if ok:
                results.append(f"{info['name']}: ✅")
            else:
                queue_message(sid, text)
                results.append(f"{info['name']}: ⏳ в черзі")
        result_summary = "\n".join(results) or "Група порожня"

    # Просто показуємо повідомлення з результатом
    await message.answer(result_summary)

    # Очищаємо стан
    await state.clear()

# Callback Назад
@dp.callback_query(lambda c: c.data == "back_main")
async def cb_back_main(query: types.CallbackQuery):
    await query.message.edit_text("Головне меню:", reply_markup=main_menu())
    await query.answer()

# Нагадування куратора
async def send_curator_hour_reminder():
    now = datetime.now()
    first_day = now.replace(day=1)

    # Знаходимо перший вівторок місяця
    first_tuesday = first_day
    while first_tuesday.weekday() != 1:  # 1 = вівторок
        first_tuesday += timedelta(days=1)

    delta_days = (first_tuesday.date() - now.date()).days
    text = None

    # Повідомлення ЗА ДЕНЬ (Завтра)
    if delta_days == 1:
        # Відправляти тільки о 09:00 та 18:00
        if now.hour in [9, 18] and now.minute == 0:
            text = "Завтра о 11:30 кураторська година."

    # Повідомлення В ДЕНЬ події (Сьогодні)
    elif delta_days == 0:
        if now.hour == 9 and now.minute == 0:
            text = "Сьогодні о 11:30 — кураторська година (11:30–12:00)."
        elif now.hour == 11 and now.minute == 25:
            text = "Через 5 хвилин починається кураторська година!"

    if text:
        for uid in subscribed_users:
            try:
                await bot.send_message(uid, text)
            except Exception as e:
                print(f"Не вдалося надіслати повідомлення {uid}: {e}")

# HTTP СЕРВЕР - ендпоінт для ESP32 опитування черг
async def handle_pending(request: web.Request) -> web.Response:
    """GET /pending?id=<student_id> — повертає перше повідомлення з черги."""
    sid = request.query.get("id", "")
    if not sid:
        return web.json_response({"error": "Missing 'id' parameter"}, status=400)

    if sid in pending_messages and pending_messages[sid]:
        msg = pending_messages[sid].pop(0)
        print(f"[Queue] Delivered message to {sid}, remaining: {len(pending_messages[sid])}")
        if not pending_messages[sid]:
            del pending_messages[sid]
        return web.json_response({"message": msg})
    else:
        return web.json_response({"message": None})

async def start_http_server():
    """Запуск aiohttp веб-сервера на порту 8080."""
    app = web.Application()
    app.router.add_get("/pending", handle_pending)
    runner = web.AppRunner(app)
    await runner.setup()
    site = web.TCPSite(runner, "0.0.0.0", 8080)
    await site.start()
    print("[HTTP] Server started on port 8080")

# RUN
async def main():
    scheduler = AsyncIOScheduler()
    # Перевірка щохвилини
    scheduler.add_job(send_curator_hour_reminder, CronTrigger(minute="0-59", hour="0-23"))
    scheduler.start()

    await bot.set_my_commands([BotCommand(command="start", description="Головне меню")])

    # Запустити HTTP сервер для ESP32 опитування
    await start_http_server()

    # Запустити Telegram polling
    await dp.start_polling(bot)

if __name__ == "__main__":
    asyncio.run(main())