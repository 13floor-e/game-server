#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>
#include <fstream>

#include "model.h"
#include "json_loader.h"

namespace json_loader {


    std::string read_file(const std::filesystem::path& json_path) {
        
        // извлекаем размер файла
        const auto& file_size = std::filesystem::file_size(json_path);

        if (file_size == 0) {
            // Файл пустой — можно сразу вернуть пустую строку
            return "";
        }

        std::ifstream file(json_path, std::ios::in | std::ios::binary);

        if (!file.is_open()) {
            std::cerr << "The file could not be opened: " << json_path << std::endl;
            return "";
        }

        // Шаг 3: читаем в строку
        std::string content(file_size, '\0');
        file.read(content.data(), file_size);

        return content;
    }

    // Вспомогательные функции
    int ToInt(const json::value& value) {
        if (auto* v = value.if_int64()) {
            return static_cast<int>(*v);
        }
        throw std::invalid_argument("Expected int");
    }

    std::string ToString(const json::value& value) {
        if (auto* v = value.if_string()) {
            return std::string(*v);
        }
        throw std::invalid_argument("Expected string");
    }

    const json::value& FindField(const json::object& obj, std::string_view key) {
        if (auto it = obj.find(std::string(key)); it != obj.end()) {
            return it->value();
        }
        throw std::invalid_argument(
            std::string("There is no required field: ") + std::string(key));
    }


    // ---------- Парсеры узлов ----------

    model::Road ParseRoad(const json::object& obj) {
        // итераторы на координаты
        auto x_0 = obj.find("x0");
        auto y_0 = obj.find("y0");

        if (x_0 == obj.end() || y_0 == obj.end()) {
            throw std::invalid_argument("Missing x0 or y0 field in road object");
        }

        const model::Point start{ ToInt(x_0->value()), ToInt(y_0->value()) };

        if (auto x1_it = obj.find("x1"); x1_it != obj.end()) {
            // Горизонтальная дорога: есть x0, y0 и x1
            const model::Point end{ ToInt(x1_it->value()), start.y };
            return model::Road(model::Road::HORIZONTAL, start, ToInt(x1_it->value()));
        } else if (auto y1_it = obj.find("y1"); y1_it != obj.end()) {
            // Вертикальная дорога: есть x0, y0 и y1
            const model::Point end{ start.x, ToInt(y1_it->value()) };
            return model::Road(model::Road::VERTICAL, start, ToInt(y1_it->value()));
        } else {
            // Нет ни x1, ни y1 — дорога из одной точки
            return model::Road(model::Road::HORIZONTAL, start, start.x);
        }
    }

    
    model::Building ParseBuilding(const json::object& obj) {
        const auto x = ToInt(FindField(obj, "x"));
        const auto y = ToInt(FindField(obj, "y"));
        const auto w = ToInt(FindField(obj, "w"));
        const auto h = ToInt(FindField(obj, "h"));

        const model::Rectangle bounds{
            { x, y },  // левый верхний угол
            { x + w, y + h }  // правый нижний угол
        };
        return model::Building{ bounds };
    }
    
    model::Office ParseOffice(const json::object& obj) {
        const model::Office::Id id{ ToString(FindField(obj, "id")) };
        const model::Point position{
            ToInt(FindField(obj, "x")),
            ToInt(FindField(obj, "y"))
        };

        model::Offset offset{ 0, 0 };
        // Для необязательных полей используем прямой поиск
        if (auto it = obj.find("offsetX"); it != obj.end()) {
            offset.dx = ToInt(it->value());
        }
        if (auto it = obj.find("offsetY"); it != obj.end()) {
            offset.dy = ToInt(it->value());
        }

        return model::Office{ std::move(id), position, offset };
    }

    // ---------- Сборка карты и игры ----------
    
    model::Map ParseMap(const json::object& obj) {

        const auto map_id = ToString(FindField(obj, "id"));

        const auto name = ToString(FindField(obj, "name"));

        const auto& roads_array = FindField(obj, "roads").as_array();

        if (roads_array.empty()) {
            throw std::invalid_argument("Map must have at least 1 stop");
        }

        model::Map map{ model::Map::Id{ map_id }, name };
        

        for (const auto& v : FindField(obj, "roads").as_array()) {
            map.AddRoad(ParseRoad(v.as_object()));
        }
        for (const auto& v : FindField(obj, "buildings").as_array()) {
            map.AddBuilding(ParseBuilding(v.as_object()));
        }
        for (const auto& v : FindField(obj, "offices").as_array()) {
            map.AddOffice(ParseOffice(v.as_object()));
        }
        return map;
    }    // Точка входа: строка -> вектор карт

    // переделать
    model::Game ParseGame(const json::value& root) {
        model::Game game;

        if (!root.is_object()) {
            throw std::invalid_argument("JSON must be an object");
        }

        if (!root.as_object().contains("maps")) { 
            throw std::invalid_argument("JSON doesn't have 'maps'"); 
        }

        const auto& maps_array = root.as_object().at("maps").as_array();
        
        //if (!maps_array.is_array()) {
        //    throw std::invalid_argument("Field 'maps' must be an array");
        //}

        for (const auto& v : maps_array) {
            game.AddMap(ParseMap(v.as_object()));
        }
        return game;
    }
    // посмотреть
    model::Game LoadGame(const std::filesystem::path& json_path) {
        // Загрузить содержимое файла json_path, например, в виде строки
        // Распарсить строку как JSON, используя boost::json::parse
        // Загрузить модель игры из файла

        std::ifstream file(json_path, std::ios::binary);
        if (!file.is_open()) {
            throw std::runtime_error("Couldn't open the file: " + json_path.string());
        }

        std::string json_str((std::istreambuf_iterator<char>(file)),
            std::istreambuf_iterator<char>());
        file.close();
        try { 
            const auto root = json::parse(json_str); 
            return json_loader::ParseGame(root); 

        } catch (const json::error& e) {
            std::cerr << "JSON error: " << "\n";
            throw json::error(e); 
        }
        return json_loader::ParseGame(json::parse(json_str));
    }

}  // namespace json_loader
