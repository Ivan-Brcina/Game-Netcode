#pragma once
#include "../Net/mySocket.hpp"
#include "../Net/myPacket.hpp"
#include "cubeGame.hpp"

#include <nlohmann/json.hpp>
#include <queue>
#include <unordered_map>

//A configuration strucutre for testing the server on different framerates as well as
//simulating different packet loss percentages. Should add more variability in there later.
struct ServerConfig {
	int packetLossPercentage = 0;
	int serverTickRate = 60;
	std::string serverIp = "";
};
void from_json(const nlohmann::json& j, ServerConfig& c);
ServerConfig loadConfig(const std::string& path);

//The main glue/god class that encapsulates the program and its states.
class Server {
	private:
		ServerConfig config;

		Address serverAddr;
		std::unordered_map<uint32_t, Address> clientAddrs;
		Socket sock;

		WriteStream wStream;
		ReadStream rStream;
		std::vector<std::queue<PacketInputs>> inputQueues;

		CubeGame game; //Change this to change the game logic handling

		void connect();
		bool readInputs();
		void dispatchPacket(const PacketInputs& packet);
		void sendSnapshot();
		bool isValidPacket(const PacketInputs& packet, const Address& clientAddr) const;

	public:
		Server(const ServerConfig& config);
		~Server() = default;

		void run();
};
