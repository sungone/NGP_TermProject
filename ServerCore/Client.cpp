
#include "pch.h"
#include "Client.h"
#include "ClientData.h"

Client::Client()
{
	int a = 5;
}

Client::~Client()
{
	//DisConnectClient();
	//::closesocket(_connectedSocket);
	//::Sleep(100);
	//::WSACleanup();
}

void Client::Init()
{
	WSADATA wsa = { 0 };
	if (::WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
	{
		ErrorHandler("ERROR: 윈속을 초기화 할 수 없습니다.");
	}

	//서버에 연결할 소켓 생성
	_connectedSocket = ::socket(AF_INET, SOCK_STREAM, 0);
	if (_connectedSocket == INVALID_SOCKET)
	{
		ErrorHandler("ERROR: 소켓을 생성할 수 없습니다.");
	}

	int nOpt = 1;

	if (::setsockopt(_connectedSocket, IPPROTO_TCP, TCP_NODELAY, (char*)&nOpt, sizeof(nOpt)) == SOCKET_ERROR)
	{
		ErrorHandler("네이글 알고리즘 OFF 실패 .");
	}


	//포트 바인딩 및 연결
	SOCKADDR_IN	svraddr = { 0 };
	svraddr.sin_family = AF_INET;
	svraddr.sin_port = htons(PortNum);
	::inet_pton(AF_INET, IPAddress, &svraddr.sin_addr);

	if (::connect(_connectedSocket, (SOCKADDR*)&svraddr, sizeof(svraddr)) == SOCKET_ERROR)
	{
		ErrorHandler("ERROR: 서버에 연결할 수 없습니다.");
	}
}

void Client::Send()
{
	// 여러요청들을 서버에게 보낼거임. 자기위치정보 보내기등등..
}

void Client::PacketDecode()
{
	MYCMD cmd;

	while (::recv(_connectedSocket, (char*)&cmd, sizeof(MYCMD), MSG_WAITALL) == sizeof(MYCMD))
	{
		switch (cmd.Code) // 명령부의 해석에 따라 
		{
		case ENUM::Connect:
			RecvConnect(cmd); // init() 이 ID를 바로 써야 해서 즉시 반영
			break;
		case ENUM::StartGame: //3명이 모임
			Post([this]() { RecvStartGame(); });
			break;
		case ENUM::DisConnectClientInfo:
		{
			int id = cmd.ClientID;
			Post([this, id]() { DisConnectClientInfo(id); });
			break;
		}
		case ENUM::ClientInfoData:
		{
			ClientInfoPacket cInfo;
			if (!RecvBody(cInfo))
				break;
			int id = cmd.ClientID;
			Post([this, id, cInfo]() { ClientInfoData(id, cInfo); });
			break;
		}
		case ENUM::BlockDataRecv:
		{
			auto info = make_shared<BlockCreateInfo>();
			if (!RecvBody(*info))
				break;
			Post([this, info]() { BlockCreateReceive(*info); });
			break;
		}
		case ENUM::CollisionResult:
		{
			CollisionResultInfo info;
			if (!RecvBody(info))
				break;
			Post([this, info]() { CollisionResultReceive(info); });
			break;
		}
		default:
			/*ErrorHandler("알수없는 명령어 수신했습니다.");*/
			break;
		}

	}

	puts("수신 스레드가 끝났습니다.");

}

void Client::Post(function<void()> task)
{
	lock_guard<mutex> guard(_taskLock);
	_tasks.push_back(std::move(task));
}

void Client::ProcessPackets()
{
	vector<function<void()>> tasks;
	{
		lock_guard<mutex> guard(_taskLock);
		tasks.swap(_tasks);
	}

	for (auto& task : tasks)
		task();
}

void Client::SendConnect()
{
	MYCMD cmd;
	cmd.Code = ENUM::Connect;
	cmd.Size = 0;
	cmd.ClientID = _clientID;

	::send(_connectedSocket, (char*)&cmd, sizeof(cmd), 0);
}

void Client::RecvConnect(MYCMD& cmd)
{
	_clientID = cmd.ClientID;

	cout << "서버로부터 " << _clientID << " 부여 받음" << "\n";
}

void Client::SendStartGame()
{
	MYCMD cmd;
	cmd.Code = ENUM::StartGame;
	cmd.Size = 0;
	cmd.ClientID = _clientID;

	::send(_connectedSocket, (char*)&cmd, sizeof(cmd), 0);
}

void Client::RecvStartGame()
{
	std::cout << "매칭 준비가 완료되었습니다!" << "\n";
	screen.ChangeScene(E::HP100);

	// 서버와 같은 규칙으로 ID별 시작 위치 지정 (서버도 이 위치로 판정 시작)
	player.SetStartPosX(GameRules::StartPosX(_clientID));
	for (auto& [id, viewer] : viewerPlayer)
		viewer->setPosX(GameRules::StartPosX(id));
}


void Client::SendMatchingCancel()
{
	MYCMD cmd;
	cmd.Code = ENUM::MatchingCancle;
	cmd.Size = 0;
	cmd.ClientID = _clientID;

	::send(_connectedSocket, (char*)&cmd, sizeof(cmd), 0);
}

void Client::InitViewerPlayer(int MyClientID)
{
	for (int i = 0; i < 3; ++i)
	{
		CreateClientPlayer(i + 1);
	}

	RemoveClientPlayer(MyClientID);
}

void Client::BlockCreateReceive(const BlockCreateInfo& info)
{
	player.crashOnce = false;

	wall.cur_idx = info.cur_idx;
	cout << "현재 Wave : " << wall.cur_idx << endl;

	for (int i = 0; i < 36; i++)
		for (int j = 0; j < 3; j++)
			wall.random_num[i][j] = info.random_num[i][j];

	for (int i = 0; i < 3; i++)
		for (int j = 0; j < 3; j++)
		{
			wall.cube[i][j].reset();
			wall.cube[i][j].setPosX(0.3f * j);
			wall.cube[i][j].setPosY(0.3f * i);
			wall.cube[i][j].setColorR(info.color[i][j][0]);
			wall.cube[i][j].setColorG(info.color[i][j][1]);
			wall.cube[i][j].setColorB(info.color[i][j][2]);
			wall.makeWall(i, j, wall.cur_idx);
		}
}

void Client::CollisionResultReceive(const CollisionResultInfo& info)
{
	// 공유 HP 와 충돌 연출은 서버 판정 결과로만 갱신
	hp = info.hp;

	if (info.hit_mask & (1 << _clientID))
	{
		player.crashOnce = true;
		cout << "Wave " << info.cur_idx << " 충돌! hp : " << hp << endl;
	}
}

void Client::ClientInfoData(int ClientID, const ClientInfoPacket& cInfo)
{
	ViewerPlayer* pViewer = FindClientPlayer(ClientID);
	if (pViewer == nullptr)
		return;

	updateViewerPosX(pViewer, cInfo.pos_x);
	updateViewerColor(pViewer, cInfo.color_r, cInfo.color_g, cInfo.color_b);
	updateViewerScale(pViewer, cInfo.scale_x, cInfo.scale_y);

	cout << "클라이언트 " << ClientID << " 의 위치정보를 받음" << '\n';
}

void Client::updateViewerPosX(ViewerPlayer* pViewer, float PosX)
{
	pViewer->setPosX(PosX);
}

void Client::updateViewerColor(ViewerPlayer* pViewer, float r, float g, float b)
{
	pViewer->setColorR(r);
	pViewer->setColorG(g);
	pViewer->setColorB(b);
}

void Client::updateViewerScale(ViewerPlayer* pViewer, float x, float y)
{
	pViewer->setScaleX(x);
	pViewer->setScaleY(y);
}

void Client::SendPlayerInfo()
{
	MYCMD cmd;
	cmd.Code = ENUM::ClientInfoData;
	cmd.Size = sizeof(ClientInfoPacket);
	cmd.ClientID = _clientID;

	::send(_connectedSocket, (char*)&cmd, sizeof(cmd), 0);

	ClientInfoPacket Packet;

	Packet.pos_x = player.getPos().x;
	Packet.color_r = player.getColor().r;
	Packet.color_g = player.getColor().g;
	Packet.color_b = player.getColor().b;
	Packet.scale_x = player.getScale().x;
	Packet.scale_y = player.getScale().y;

	::send(_connectedSocket, (char*)&Packet, sizeof(Packet), 0);
}

void Client::CreateClientPlayer(int ClientID)
{
	if (viewerPlayer.find(ClientID) == viewerPlayer.end())
	{
		ViewerPlayer* newPlayer = new ViewerPlayer();
		viewerPlayer[ClientID] = newPlayer;
	}
}

ViewerPlayer* Client::FindClientPlayer(int ClientID)
{
	auto it = viewerPlayer.find(ClientID);

	if (it != viewerPlayer.end())
	{
		return it->second;
	}
	else
	{
		return nullptr;
	}
}

void Client::RemoveClientPlayer(int ClientID)
{
	auto it = viewerPlayer.find(ClientID);
	if (it != viewerPlayer.end())
	{
		it->second->isRender = false;
	}
}

void Client::Reset()
{
	MYCMD cmd;
	cmd.Code = ENUM::GAMEOVER;
	cmd.Size = 0;
	cmd.ClientID = _clientID;
	::send(_connectedSocket, (char*)&cmd, sizeof(cmd), 0);
}

void Client::DisConnectClient()
{

	MYCMD cmd;
	cmd.Code = ENUM::DisconnectClient;
	cmd.Size = 0;
	cmd.ClientID = _clientID;

	::send(_connectedSocket, (char*)&cmd, sizeof(cmd), 0);

};

void Client::DisConnectClientInfo(int ClientID)
{
	std::cout << ClientID << " 접속 종료\n";

	RemoveClientPlayer(ClientID);
}


