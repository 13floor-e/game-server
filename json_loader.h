#pragma once

#include <filesystem>
#define BOOST_JSON_STATIC_LINK
#include <boost/json.hpp>
#include "model.h"


namespace json_loader {

	namespace json = boost::json;

	model::Map ParseMap(const json::object& obj);

	model::Game ParseGame(const json::value& root);

	model::Game LoadGame(const std::filesystem::path& json_path);

	std::string read_file(const std::filesystem::path& json_path);

	int ToInt(const json::value& value);

	std::string ToString(const json::value& value);

	const json::value& FindField(const json::object& obj, std::string_view key);

	model::Road ParseRoad(const json::object& obj);

	model::Building ParseBuilding(const json::object& obj);

	model::Office ParseOffice(const json::object& obj);

}  // namespace json_loader