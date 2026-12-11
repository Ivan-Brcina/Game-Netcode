#pragma once
#include "../Socket-Packet/mySocket.hpp"
#include "../Socket-Packet/myPacket.hpp"
#include "cubeGame.hpp"

#include <queue>

#include <unordered_map>

class Server {
	private:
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
		Server(const char* serverIPv4);
		~Server() = default;

		void run();
};
