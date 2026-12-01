#pragma once

#include <string>

#include <QString>

#include "core/Message.h"

// Ключи ядра -> переведённые строки. Исходный язык каталога - английский.
namespace translations {

QString text(const std::string& key);
QString format(const Message& message);

}  // namespace translations
