#include <cstdlib>
#include <iostream>
#include <string>
#include <fstream>

#include <cpr/cpr.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

int main(int argc, char* argv[]) {
    if (argc < 3 || std::string(argv[1]) != "-p") {
        std::cerr << "Expected first argument to be '-p'" << std::endl;
        return 1;
    }

    std::string prompt = argv[2];

    if (prompt.empty()) {
        std::cerr << "Prompt must not be empty" << std::endl;
        return 1;
    }

    const char* api_key_env = std::getenv("OPENROUTER_API_KEY");
    const char* base_url_env = std::getenv("OPENROUTER_BASE_URL");

    std::string api_key = api_key_env ? api_key_env : "";
    std::string base_url = base_url_env ? base_url_env : "https://openrouter.ai/api/v1";

    if (api_key.empty()) {
        std::cerr << "OPENROUTER_API_KEY is not set" << std::endl;
        return 1;
    }
    bool in_loop = true;
    json message = json::array();
    message.push_back({{"role", "user"}, {"content", prompt}});
    while(in_loop){
        json request_body = {
            {"model", "anthropic/claude-haiku-4.5"},
            {"messages", message},
            {"tools",json::array({
                {
                    {"type", "function"},
                    {"function", {
                        {"name", "Read"},
                        {"description", "Read and return the contents of a file"},
                        {"parameters", {
                        {"type", "object"},
                        {"properties", {
                            {"file_path", {
                            {"type", "string"},
                            {"description", "The path to the file to read"}
                            }}
                        }},
                        {"required", json::array({"file_path"})}
                        }}
                    }}
                    },{
                    {"type", "function"},
                    {"function", {
                        {"name", "Write"},
                        {"description", "Write content to a file"},
                        {"parameters", {
                        {"type", "object"},
                        {"properties", {
                            {"file_path", {
                            {"type", "string"},
                            {"description", "The path to the file to write to"}
                            }},
                            {"content", {
                            {"type", "string"},
                            {"description", "The content to write to the file"}
                            }}
                        }},
                        {"required", json::array({"file_path", "content"})}
                        }}
                    }}
            },{
                {"type", "function"},
                {"function", {
                    {"name", "bash"},
                    {"description", "Execute a shell command"},
                    {"parameters", {
                    {"type", "object"},
                    {"properties", {
                        {"command", {
                        {"type", "string"},
                        {"description", "The shell command to execute"}
                        }}
                    }},
                    {"required", json::array({"command"})}
                    }}
                }}
            
            }
        }
        
        )}
        };

        cpr::Response response = cpr::Post(
            cpr::Url{base_url + "/chat/completions"},
            cpr::Header{
                {"Authorization", "Bearer " + api_key},
                {"Content-Type", "application/json"}
            },
            cpr::Body{request_body.dump()}
        );

        if (response.status_code != 200) {
            std::cerr << "HTTP error: " << response.status_code << std::endl;
            return 1;
        }

        json result = json::parse(response.text);

        if (!result.contains("choices") || result["choices"].empty()) {
            std::cerr << "No choices in response" << std::endl;
            return 1;
        }

        json assistant_message = result["choices"][0]["message"];
        message.push_back(assistant_message);
        // You can use print statements as follows for debugging, they'll be visible when running tests.
        std::cerr << "Logs from your program will appear here!" << std::endl;
        if(result["choices"][0]["message"]["tool_calls"].empty() || result["choices"][0]["message"]["tool_calls"].is_null()) {
            std::cerr << "NO tool calls were present in the response" << std::endl;
            // TODO: Uncomment the line below to pass the first stage
            std::cout << result["choices"][0]["message"]["content"].get<std::string>() << std::endl;
            in_loop = false;
            // return 0;
        }
        // json tool = result["choices"][0]["message"]["tool_calls"][0]["function"];
        else{
            for(int i = 0; i < result["choices"][0]["message"]["tool_calls"].size(); i++){
                std::string content;
                if (result["choices"][0]["message"]["tool_calls"][i]["function"]["name"].get<std::string>() == "Read") {
                    std::string arg_str = result["choices"][0]["message"]["tool_calls"][i]["function"]["arguments"].get<std::string>();
                    json args = json::parse(arg_str);
                    std::string arg = args["file_path"].get<std::string>();
                    std::ifstream file(arg);
                    // std::cout << "Attempting to read file: " << arg << std::endl;
                    if (!file.is_open()) {
                        std::cerr << "Failed to open file: " << arg << std::endl;
                        return 1;
                    }
                    std::string content0((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
                    // std::cout << content;
                    content = content0;
                    file.close();
                }else if(result["choices"][0]["message"]["tool_calls"][i]["function"]["name"].get<std::string>() == "Write"){
                    std::string arg_str = result["choices"][0]["message"]["tool_calls"][i]["function"]["arguments"].get<std::string>();
                    json args = json::parse(arg_str);
                    std::string arg1 = args["file_path"].get<std::string>();
                    std::string arg2 = args["content"].get<std::string>();

                    std::ofstream new_file(arg1);
                    // std::cout << "Attempting to read file: " << arg << std::endl;
                    
                    new_file << arg2;
                    new_file.close();
                    
                    content = "Wrote to file: " + arg1;
                }else if (result["choices"][0]["message"]["tool_calls"][i]["function"]["name"].get<std::string>() == "bash") {
                    std::string arg_str = result["choices"][0]["message"]["tool_calls"][i]["function"]["arguments"].get<std::string>();
                    json args = json::parse(arg_str);
                    std::string command = args["command"].get<std::string>();
                    command += " > output.txt 2>&1";

                    // Execute the shell command
                    int exit_code = system(command.c_str());
                    std::ifstream output_file("output.txt");
                    std::string output_content((std::istreambuf_iterator<char>(output_file)), std::istreambuf_iterator<char>());
                    output_file.close();
                    std::remove("output.txt");
                    content = "Command: " + command + "\nExit code: " + std::to_string(exit_code) + "\nOutput:\n" + output_content;
                }

                message.push_back({{"role", "tool"}, {"tool_call_id", result["choices"][0]["message"]["tool_calls"][i]["id"].get<std::string>()}, {"content", content}});
            }
        }
    }
    return 0;
}
