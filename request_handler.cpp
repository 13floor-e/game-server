#include "request_handler.h"
#include <map>
#include <filesystem>
namespace http_handler {

    // Вспомогательная функция для определения MIME‑типа
    std::string RequestHandler::GetContentType(const std::string& extension) {
        static const std::map<std::string, std::string> mime_types = {
            { ".html", "text/html" },
            { ".css", "text/css" },
            { ".js", "application/javascript" },
            { ".png", "image/png" },
            { ".jpg", "image/jpeg" },
            { ".jpeg", "image/jpeg" },
            { ".gif", "image/gif" },
            { "", "application/octet-stream" } // для неизвестных типов
        };

        auto it = mime_types.find(extension);
        return it != mime_types.end() ? it->second : "application/octet-stream";
    }


    


}  // namespace http_handler