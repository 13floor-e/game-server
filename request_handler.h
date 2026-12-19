#pragma once
#include "model.h"
#include "tagged.h"
#include <vector>
#include <array>
#include <utility>
#include <string>
#include <fstream>
#include <filesystem>
#define BOOST_BEAST_USE_STD_STRING_VIEW
#include <boost/beast/http.hpp>

#include <boost/json.hpp>

namespace http_handler {
    namespace beast = boost::beast;
    namespace http = beast::http;
    namespace json = boost::json;
    namespace fs = std::filesystem;

    class RequestHandler {
    public:
        explicit RequestHandler(model::Game& game)
            : game_{ game } {
        }

        RequestHandler(const RequestHandler&) = delete;
        RequestHandler& operator=(const RequestHandler&) = delete;

        template <typename Body, typename Allocator, typename Send>
        void operator()(boost::beast::http::request<Body, boost::beast::http::basic_fields<Allocator>>&& req, Send&& send) {

            // ПРОВЕРКА МЕТОДА 
            if (req.method() != boost::beast::http::verb::get) {
                auto error_json = boost::json::object{
                    { "code", "badRequest" },
                    { "message", "Method not allowed" }
                };
                http::response<http::string_body> response{
                http::status::bad_request,
                req.version()
                };

                response.set(http::field::content_type, "application/json");
                response.body() = json::serialize(error_json);
                response.prepare_payload();

                send(std::move(response));
                return;
            }
           
            // 2. ОБРАБОТКА СТАТИЧЕСКИХ ФАЙЛОВ (Сначала проверяем, НЕ API ли это)
            const auto target_view = req.target();
            const std::string target_str(target_view.data(), target_view.size());
            if (target_str.find("/api/") != 0) {
                // Вызываем твою функцию обработки статики
                // Важно: передаем req по ссылке или move, в зависимости от сигнатуры HandleStaticFiles
                HandleStaticFiles(std::move(req), std::forward<Send>(send));
                return;
            }

            // 3. МАРШРУТИЗАЦИЯ API
            if (target_str == "/api/v1/maps") {
                // Возврат списка карт
               // auto maps_json = SerializeMapsList(game_.GetMaps());

                //------------
                //const auto& maps_collection = game_.GetMaps();

                //// Создаём вектор указателей, который нужен SerializeMapsList
                //std::vector<model::Map*> maps_ptr_vec;
                //maps_ptr_vec.reserve(maps_collection.size());

                //for (auto& map_obj : maps_collection) {
                //    maps_ptr_vec.push_back(&map_obj);
                //}

                //auto maps_json = SerializeMapsList(maps_ptr_vec);
                //--------------
                const auto& maps_collection = game_.GetMaps(); // Тип: const std::vector<model::Map>&

                std::vector<const model::Map*> maps_ptr_vec;
                maps_ptr_vec.reserve(maps_collection.size());

                for (const auto& map_obj : maps_collection) {
                    // map_obj имеет тип const model::Map&, &map_obj -> const model::Map*
                    maps_ptr_vec.push_back(&map_obj);
                }

                // Передаем вектор правильных указателей
                auto maps_json = SerializeMapsList(maps_ptr_vec);

                http::response<http::string_body> response{
                    http::status::ok,
                    req.version()
                };
                response.set(http::field::content_type, "application/json");
                response.body() = std::move(maps_json);
                response.prepare_payload();

                send(std::move(response));

            }
            else if (target_str.find("/api/v1/maps/") == 0) {
                // Обработка карты по ID
                const model::Map::Id map_id{ ExtractMapId(target_str) };
                auto map_ptr = game_.FindMap(map_id);

                if (map_ptr) {
                    auto map_json = SerializeMap(*map_ptr);

                    http::response<http::string_body> response{
                        http::status::ok,
                        req.version()
                    };
                    response.set(http::field::content_type, "application/json");
                    response.body() = std::move(map_json);
                    response.prepare_payload();

                    send(std::move(response));
                }
                else {
                    // Карта не найдена (404)
                    auto error_json = boost::json::object{
                        { "code", "mapNotFound" },
                        { "message", "Map not found" }
                    };
                    http::response<http::string_body> response{
                    http::status::bad_request,
                    req.version()
                    };

                    response.set(http::field::content_type, "application/json");
                    response.body() = json::serialize(error_json);
                    response.prepare_payload();

                    send(std::move(response));
                }
            }
            else {
                // Любой другой путь, начинающийся с /api/, но не совпадающий с шаблонами (400)
                auto error_json = boost::json::object{
                    { "code", "badRequest" },
                    { "message", "Bad request" }
                };
                http::response<http::string_body> response{
                http::status::bad_request,
                req.version()
                };

                response.set(http::field::content_type, "application/json");
                response.body() = json::serialize(error_json);
                response.prepare_payload();

                send(std::move(response));
            }
        }

    private:

        std::string GetContentType(const std::string& extension);

        // Извлечение ID карты из пути /api/v1/maps/{id}
        static std::string ExtractMapId(const std::string& target) {
            std::string prefix = "/api/v1/maps/"; // constexpr auto
            size_t size = prefix.size();
            return target.substr(size);
        }

        // Сериализация списка карт (только id и name)
        // std::vector<const model::Map*>& maps
        static std::string SerializeMapsList(const std::vector<const model::Map*>& maps) {
            json::array arr;
            for (const auto* map : maps) {
                arr.emplace_back(json::object{
                    { "id", *map->GetId() },
                    { "name", map->GetName() }
                    });
            }
            return json::serialize(arr);
        }


        // Сериализация полной карты
        static std::string SerializeMap(const model::Map& map) {
            // Здесь нужно сериализовать все поля карты: id, name, roads, buildings, offices
            // Можно переиспользовать логику из json_handler или написать новую
            json::object obj;
            obj["id"] = *map.GetId(); // возможно исключение
            obj["name"] = map.GetName();
            
            json::array roads_arr;

            for (const auto& road : map.GetRoads()) {
                roads_arr.emplace_back(ParseRoadToJson(road));  
            }

            obj["roads"] = std::move(roads_arr);

            json::array buildings_arr;
            for (const auto& building : map.GetBuildings()) {
                buildings_arr.emplace_back(ParseBuildingToJson(building));  // см. ниже
            }
            obj["buildings"] = std::move(buildings_arr);

            // Сериализация офисов
            json::array offices_arr;
            for (const auto& office : map.GetOffices()) {
                offices_arr.emplace_back(ParseOfficeToJson(office));  // см. ниже
            }
            obj["offices"] = std::move(offices_arr);

            return json::serialize(obj);
        }

        static json::value ParseRoadToJson(const model::Road& road) {
            if (road.IsHorizontal()) { 
                return json::object{ 
                    { "x0", road.GetStartX() },
                    { "y0", road.GetStartY() },
                    { "x1", road.GetEndX()   } 
                };
            } else { 
                return json::object{ 
                    { "x0", road.GetStartX() },
                    { "y0", road.GetStartY() },
                    { "y1", road.GetEndY()   } 
                }; 
            } 
        }
        static json::value ParseBuildingToJson(const model::Building& building) {
            const auto& bounds = building.GetBounds();
            const auto& top_left = bounds.top_left();

            const auto& bottom_right = bounds.bottom_right();

            return json::object{ 
                { "x", top_left.x },
                { "y", top_left.y },
                { "w", bottom_right.x - top_left.x },
                { "h", bottom_right.y - top_left.y } 
            };
        }

        static json::value ParseOfficeToJson(const model::Office& office) {

            return json::object{ 
                { "id", *office.GetId() },
                { "x", office.GetPosition().x },
                { "y", office.GetPosition().y },
                { "offsetX", office.GetOffset().dx },
                { "offsetY", office.GetOffset().dy } 
            };
        }

        // Обработка статических файлов (картинки, HTML и т. п.)
        template <typename Body, typename Allocator, typename Send>
        void HandleStaticFiles(
            http::request<Body, http::basic_fields<Allocator>>&& req,
            Send&& send) {

            //auto target = req.target().to_string();
            auto target = std::string(req.target());
            // Формируем путь к файлу
            fs::path file_path = fs::path("www") / target; // Предполагаем, что статика лежит в папке www

            try {
                // Проверяем существование и читаемость файла
                if (!fs::exists(file_path) || !fs::is_regular_file(file_path)) {
                    // Файл не найден — возвращаем 404
                    auto error_json = boost::json::object{
                        { "code", "fileNotFound" },
                        { "message", "File not found" }
                    };

                    http::response<http::string_body> response{
                    http::status::not_found,
                    req.version()
                    };

                    response.set(http::field::content_type, "application/json");
                    response.body() = json::serialize(error_json);
                    response.prepare_payload();

                    send(std::move(response));
                    return;
                }

                // Читаем файл в память
                std::ifstream file(file_path, std::ios::binary);
                if (!file.is_open()) {
                    auto error_json = boost::json::object{
                        { "code", "internalError" },
                        { "message", "Cannot read file" }
                    };
                    http::response<http::string_body> response{
                    http::status::internal_server_error,
                    req.version()
                    };

                    response.set(http::field::content_type, "application/json");
                    response.body() = json::serialize(error_json);
                    response.prepare_payload();

                    send(std::move(response));

                    return;
                }

                std::string file_content((std::istreambuf_iterator<char>(file)),
                    std::istreambuf_iterator<char>());
                file.close();
                // Определяем MIME‑тип по расширению файла
                std::string content_type = GetContentType(file_path.extension().string());

                // Отправляем файл клиенту

                http::response<http::string_body> response{
                http::status::ok,
                req.version()
                };

                response.set(http::field::content_type, content_type);
                response.body() = file_content;
                send(std::move(response));

            }
            catch (const std::exception& ex) {
                auto error_json = boost::json::object{
                    { "code", "internalError" },
                    { "message", ex.what() }
                };
                http::response<http::string_body> response{
                               http::status::internal_server_error,
                               req.version()
                };

                response.set(http::field::content_type, "application/json");
                response.body() = json::serialize(error_json);
                response.prepare_payload();

                send(std::move(response));
            }
        }

        model::Game& game_;
        
    };

    
}  // namespace http_handler

        //{
        //    // Здесь вызовите функционал http_server для отдачи статики
        //    // Например, если в http_server есть готовый метод:
        //    // http_server::ServeStatic(std::move(req), std::forward<Send>(send));
        //    http_server::ServeStatic(std::move(req), std::forward<Send>(send));
        //}
       // void HandleHttpRequest(const http_server::Request& req, http_server::ResponseSender sender);

        //template <typename Body, typename Allocator, typename Send>
        //void operator()(http::request<Body, http::basic_fields<Allocator>>&& req, Send&& send) {
        //    if (req.target() == "/api/v1/maps") {
        //        // Получить список карт из модели
        //        const auto& maps = game_.GetMaps();

        //        // сереализировать карты в json
        //        const auto& json_body = SerializeMapsList(maps);

        //        // отправляем ответ
        //        send(http::status::ok, { { "Content-Type", "application/json" } }, json_body);
        //    
        //    }
        //    else if (req.target().starts_with("/api/v1/maps/")) {
        //        const auto map_id = ExtractMapId(req.target());

        //        if (auto& map = game_.FindMap(map_id)) {
        //            const auto json_body = SerializeMap(*map);
        //            // 200
        //            send(http::status::ok,
        //                { { "Content-Type", "application/json" } },
        //                json_body);
        //        }
        //        else {
        //            const auto error_json = json::object{
        //                            { "code", "mapNotFound" },
        //                            { "message", "Map not found" }
        //            };
        //            // 404
        //            send(http::status::not_found,
        //                { { "Content-Type", "application/json" } },
        //                json::serialize(error_json));
        //        }
        //    }
        //    else if (req.target().starts_with("/api/")) {
        //        // Неизвестный API‑маршрут
        //        const auto error_json = json::object{
        //            { "code", "badRequest" },
        //            { "message", "Bad request" }
        //        };
        //        send(http::status::bad_request,
        //            { { "Content-Type", "application/json" } },
        //            json::serialize(error_json));
        //    }
        //    else {
        //        HandleStaticFiles(std::move(req), std::forward<Send>(send));
        //    }
        //}