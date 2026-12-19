#include "../../include/Cubes/cubesServer.hpp"
#include "../../include/Net/myPacket.hpp"

#include <chrono>
#include <system_error>
#include <iostream>
#include <fstream>

using namespace std::chrono;

//Necessary for reading from the json file
void from_json(const nlohmann::json& j, ServerConfig& config) {
	config.serverIp = j.value("IPv4", config.serverIp);
	config.packetLossPercentage = j.value("packetLoss%", config.packetLossPercentage);
	config.serverTickRate = j.value("tickRate", config.serverTickRate);
}

ServerConfig loadConfig(const std::string& path) {
	std::ifstream configFile{path};
	if(!configFile) 
		throw std::runtime_error("Cannot open config file at path:" + path);
	nlohmann::json j = nlohmann::json::parse(configFile);
	return j.get<ServerConfig>();
}


Server::Server(const ServerConfig& sConfig) : config(sConfig), serverAddr(config.serverIp.c_str(), 9000) {
	try {
		sock.open();
		sock.bind(serverAddr);
	} catch (std::system_error& e) {
		std::cerr<<e.what()<<std::endl;
	}

	connect();
}

//Waits for both players, expects two PacketHellos, writes down who they came from, stores them in a std::unordered_map,
//sends back the helloPacket with each players id attached, telling them to start running. Then starts run{)-ning()
//The unordered_map starts indexing from 1.

void Server::connect() {
	Address clientAddr;

	//Handles the two players who MUST connect
	for(int i = 0; i < 2;) {
		PacketHello helloPacket;
		std::cout << "Waiting for player " << i + 1 << std::endl;
		try {
			sock.receive(&clientAddr, rStream.getBuffer());
			helloPacket.serializeData(rStream);

			if(helloPacket.getId() == uint32_t{0}) {
				clientAddrs.emplace(++i,clientAddr);
				inputQueues.push_back(std::queue<PacketInputs>{});
			} else {
				throw std::runtime_error("Server received a non 0 id on connect()\n");
			}

		} catch(std::system_error& e) {
			std::cerr<<e.what()<<std::endl;
		} catch(std::runtime_error& e) {
			std::cerr<<e.what()<<std::endl;
		} catch(std::invalid_argument& e) {
			std::cout<<e.what()<<std::endl;
			continue;
		}

		std::cout << "Server received the " << i+1 << ". hello packet with id = " << helloPacket.getId() <<
								 " and packet type = " << helloPacket.getType() << ", expected 4\n";
	}
	//Broadcasts the IDs back to all the connected players
	for(auto& client : clientAddrs) {

		PacketHello startRunningPacket(client.first);
		startRunningPacket.serializeData(wStream);
		std::cout << "Server sent out a start packet\n";
		std::cout << startRunningPacket.getType() << "\n";
		try {
			sock.send(&client.second, wStream.getBuffer());
		} catch(std::system_error& e) {
			std::cerr << e.what() << std::endl;
		} catch(std::runtime_error& e) {
			std::cerr << e.what() << std::endl;
		}

	}
	sock.setNonBlocking(true);
	std::cout << "Server running...\n";
}

//I need to have a loop here to utilize the entire tick time window for everything there is
//to read inside the buffer. Which means I will have to change the socket to return 
//the WOULD_BLOCK signal in case it's empty (Already done)
//
//I should actually separate this into read, simulate and send methods.
//I am thinking of a vector filled with Packet classes (If even possible)
//which the read function will simply fill out. 
//Simulate will read from there, update the world and clear that vector.
//Send will then use the p1 and p2 to construct a single snapshot packet and send it away
//
//The other way is to simply simulate the changes as packets are read. The first method
//feels slower, but I have no idea if it's even close to a significant slowdown.
//

//Returns false if there was nothing to read for the entire time the function is running. True otherwise
bool Server::readInputs() {
	bool filled = false;

	while(true) { 

		Address clientAddr;

		try {
			sock.receive(&clientAddr, rStream.getBuffer());
		} catch(std::system_error& e) {
			std::cerr<<e.what()<<std::endl;
		} catch (bool wouldBlock) { //If there is nothing else to read, break
			break;
		}
		std::cout << "Input read\n";

		PacketInputs packet{};
		packet.serializeData(rStream);
		//If a packet arrived from an unregistered address or with an invalid id,
		//resets the readStream buffer and reads again (possibly should instead exit the loop)
		if(!isValidPacket(packet, clientAddr)) {
			rStream.getBuffer().reset();
			continue;
		}

		filled = true;
		dispatchPacket(packet);
	}
	return filled;
}

//Fowards a freshly received input packet into the appropriate input queue
//
//At the point when this function is called, the packet itself as well as its
//sender should already be validated when received. This means that there should
//always be an adequate queue that exists. Also if the queue size is greater than 10,
//in order to avoid further congestion, the older packets are dropped in favor of new ones.
void Server::dispatchPacket(const PacketInputs& packet) {
	std::queue<PacketInputs>& currentQueue = inputQueues.at(packet.getId()-1);
	if(currentQueue.size() >= 10) {
		currentQueue.pop();
	}
	currentQueue.push(packet);
}


//Checks if the received packet came from a registered client address and if the player id
//is valid for that address.
bool Server::isValidPacket(const PacketInputs& packet, const Address& clientAddr) const {
	for(const auto& addrPair : clientAddrs) {
		if(addrPair.second == clientAddr && addrPair.first == packet.getId())
			return true;
	}
	return false;
}

//Takes the player states, packs them into a snapshot packet and sends that to loopback again.
//Here I don't like how the data is serialized again for each player, but currently I have no idea
//how to neatly avoid that case.

void Server::sendSnapshot() {

	PacketSnapshot snapshot{game.getPositions()};

	for(auto& client : clientAddrs) {
		snapshot.serializeData(wStream);
		try {
			sock.send(&client.second, wStream.getBuffer());
		} catch(std::system_error& e) {
			std::cerr << e.what() << std::endl;
		} catch(std::runtime_error& e) {
			std::cerr << e.what() << std::endl;
		}
	}
}

//This code makes sure the actual working loop happens 60 times a second.
//This is implemtented by a simple time_point boundary that's offset each 
//16667 microseconds. The client side is more standard with a proper accumulator system

//There is also the technique to send the server to sleep until it's time 
//to do a "tick". That way I can save CPU resources.

//A potential idea for a potential problem is to make dt dynamic based on whether
//the server finished the whole work during one tick time interval. Of course thought 
//out in more detail

//Should I send snapshots only when the game state changes or literally always?
//For now it'll be always

//Should add a queue system for the inputs. //Done
//
void Server::run() {
    time_point<steady_clock> start = steady_clock::now();
		auto dt = microseconds(16667); // 60fps
		time_point<steady_clock> accumulator = start + dt;
		bool loop = true;

		while(loop) {
			time_point<steady_clock> currentTime = steady_clock::now();
			while(currentTime >= accumulator) {

				if (readInputs())
					game.step(this->inputQueues);

				sendSnapshot();
				accumulator += dt;
			}
		}
}


int main(int argc, char** argv) {
	
	if (argc != 2) {
		std::cout << "Usage: cubesServer serverConfig.json\n";
		return 0;
	}

	std::string configPath{argv[1]};

	try {
		ServerConfig config = loadConfig(configPath);
		Server server{config};
		server.run();
	} catch (std::runtime_error& e) {
		std::cout << "Error: " << e.what() << "\n";
	}
}
