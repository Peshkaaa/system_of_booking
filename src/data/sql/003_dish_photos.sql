-- Миграция v3: поддержка пользовательских и выбранных фотографий блюд
ALTER TABLE dishes ADD COLUMN image_path TEXT NOT NULL DEFAULT '';
