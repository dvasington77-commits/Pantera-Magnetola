import os
import shutil
import re
import hashlib
import random

def transliterate(text):
    mapping = {
        'а': 'a', 'б': 'b', 'в': 'v', 'г': 'g', 'д': 'd',
        'е': 'e', 'ё': 'e', 'ж': 'zh', 'з': 'z', 'и': 'i',
        'й': 'y', 'к': 'k', 'л': 'l', 'м': 'm', 'н': 'n',
        'о': 'o', 'п': 'p', 'р': 'r', 'с': 's', 'т': 't',
        'у': 'u', 'ф': 'f', 'х': 'h', 'ц': 'ts', 'ч': 'ch',
        'ш': 'sh', 'щ': 'sch', 'ъ': "'", 'ы': 'y', 'ь': "'",
        'э': 'e', 'ю': 'yu', 'я': 'ya',
        'А': 'A', 'Б': 'B', 'В': 'V', 'Г': 'G', 'Д': 'D',
        'Е': 'E', 'Ё': 'E', 'Ж': 'Zh', 'З': 'Z', 'И': 'I',
        'Й': 'Y', 'К': 'K', 'Л': 'L', 'М': 'M', 'Н': 'N',
        'О': 'O', 'П': 'P', 'Р': 'R', 'С': 'S', 'Т': 'T',
        'У': 'U', 'Ф': 'F', 'Х': 'H', 'Ц': 'Ts', 'Ч': 'Ch',
        'Ш': 'Sh', 'Щ': 'Sch', 'Ъ': "'", 'Ы': 'Y', 'Ь': "'",
        'Э': 'E', 'Ю': 'Yu', 'Я': 'Ya'
    }
    return ''.join(mapping.get(ch, ch) for ch in text)

def get_md5(filepath):
    hash_md5 = hashlib.md5()
    with open(filepath, "rb") as f:
        for chunk in iter(lambda: f.read(4096), b""):
            hash_md5.update(chunk)
    return hash_md5.hexdigest()

def process_folder():
    SOURCE_FOLDER = input("Введите путь к папке с песнями: ").strip()
    if not os.path.isdir(SOURCE_FOLDER):
        print("❌ Папка не найдена.")
        return

    TARGET_FOLDER = os.path.join(SOURCE_FOLDER, "Number")

    if not os.path.isdir(TARGET_FOLDER):
        print("📁 Папка 'Number' не найдена. Создаю новую и нумерую все файлы...")
        os.makedirs(TARGET_FOLDER, exist_ok=True)

        files = [f for f in os.listdir(SOURCE_FOLDER) 
                 if f.lower().endswith(('.mp3', '.wav', '.flac', '.aac', '.ogg'))]
        random.shuffle(files)

        if not files:
            print("❌ В папке нет аудиофайлов.")
            return

        playlist = []
        for idx, filename in enumerate(files, start=1):
            new_name = f"{idx:04d}.mp3"
            src = os.path.join(SOURCE_FOLDER, filename)
            dst = os.path.join(TARGET_FOLDER, new_name)
            shutil.copy2(src, dst)

            name_no_ext = os.path.splitext(filename)[0]
            name_no_ext = re.sub(r'_\d+$', '', name_no_ext)
            name_no_ext = re.sub(r'_\d+', '', name_no_ext)
            name_no_ext = re.sub(r'\[\d+\]', '', name_no_ext)
            name_no_ext = re.sub(r'\s+', ' ', name_no_ext).strip()

            if ' - ' in name_no_ext:
                author, title = name_no_ext.split(' - ', 1)
            elif ' / ' in name_no_ext:
                author, title = name_no_ext.split(' / ', 1)
            else:
                author = "Unknown"
                title = name_no_ext

            author = transliterate(author)
            title = transliterate(title)

            playlist.append(f"{new_name}|{author} - {title}")

        with open(os.path.join(TARGET_FOLDER, "playlist.txt"), 'w', encoding='utf-8') as f:
            f.write('\n'.join(playlist))

        print(f"✅ Готово! Папка {TARGET_FOLDER} создана, {len(files)} треков добавлено в случайном порядке.")

    else:
        print("📂 Папка 'Number' найдена. Проверяю новые файлы...")

        existing_hashes = set()
        for f in os.listdir(TARGET_FOLDER):
            if f.endswith('.mp3') and f[:4].isdigit():
                filepath = os.path.join(TARGET_FOLDER, f)
                existing_hashes.add(get_md5(filepath))

        all_files = [f for f in os.listdir(SOURCE_FOLDER) 
                     if f.lower().endswith(('.mp3', '.wav', '.flac', '.aac', '.ogg'))]

        new_files = []
        for f in all_files:
            src = os.path.join(SOURCE_FOLDER, f)
            file_hash = get_md5(src)
            if file_hash not in existing_hashes:
                new_files.append(f)

        if not new_files:
            print("✅ Новых файлов нет.")
            return

        existing_numbers = []
        for f in os.listdir(TARGET_FOLDER):
            if f.endswith('.mp3') and f[:4].isdigit():
                existing_numbers.append(int(f[:4]))
        next_num = max(existing_numbers) + 1 if existing_numbers else 1

        playlist_path = os.path.join(TARGET_FOLDER, "playlist.txt")
        with open(playlist_path, 'a', encoding='utf-8') as pl:
            for idx, filename in enumerate(new_files, start=next_num):
                new_name = f"{idx:04d}.mp3"
                src = os.path.join(SOURCE_FOLDER, filename)
                dst = os.path.join(TARGET_FOLDER, new_name)
                shutil.copy2(src, dst)

                name_no_ext = os.path.splitext(filename)[0]
                name_no_ext = re.sub(r'_\d+$', '', name_no_ext)
                name_no_ext = re.sub(r'_\d+', '', name_no_ext)
                name_no_ext = re.sub(r'\[\d+\]', '', name_no_ext)
                name_no_ext = re.sub(r'\s+', ' ', name_no_ext).strip()

                if ' - ' in name_no_ext:
                    author, title = name_no_ext.split(' - ', 1)
                elif ' / ' in name_no_ext:
                    author, title = name_no_ext.split(' / ', 1)
                else:
                    author = "Unknown"
                    title = name_no_ext

                author = transliterate(author)
                title = transliterate(title)

                pl.write(f"{new_name}|{author} - {title}\n")

        print(f"✅ Добавлено {len(new_files)} новых треков в {TARGET_FOLDER}")
        print(f"📄 Плейлист обновлён")


print("🔄 Скрипт запущен. Для выхода нажмите 'q' или 'выход'.\n")

while True:
    process_folder()
    choice = input("\n🔄 Обработать другую папку? (Enter — продолжить, 'q' — выход): ").strip().lower()
    if choice in ('q', 'выход', 'exit'):
        print("👋 Выход. Пока!")
        break

