#include "pch.h"
#include "wall.h"
#include "ClientData.h"
#include "TimeManager.h"
#define CUBE_INDEX_COUNT 36

// 랜덤 함수
std::random_device rd;
std::mt19937 gen(rd());
std::uniform_int_distribution<int> dis(0, 99);

void Cube::init()
{
	const vector<float> CubeVertices = 
	{

		-0.5f, 0.f, -1.f,
		-0.2f, 0.f, -1.f,
		-0.5f , 0.3f , -1.f,
		-0.2f , 0.3f , -1.f,

		 -0.5f, 0.f, -0.7f,
		-0.2f, 0.f, -.7f,
		-0.5f , 0.3f , -.7f,
		-0.2f , 0.3f , -.7f,
	};


	vector<float> CubeColors;
	for (int i = 0; i < 8; i++)
	{
		CubeColors.push_back(1.f);
		CubeColors.push_back(0.f);
		CubeColors.push_back(0.f);
	}

	const vector<GLubyte> CubeIndices = {

		// 앞면
		4 , 5 , 7,
		7 , 6 , 4,
		// 뒷면
		1 , 0 , 3,
		0 , 2 , 3,
		// 바닥면
		1 , 5 , 4,
		4 , 0 , 1,
		// 윗면
		3 , 2 , 6,
		6 , 7 , 3,
		// 오른쪽면
		1 , 3 , 7,
		7 , 5 , 1,
		// 왼쪽면
		6 , 2 , 0,
		0 , 4 , 6,
	};

	initModel(CubeVertices, CubeColors, CubeIndices);
	color.r = 1.0f;
	color.g = 0.0f;
	color.b = 0.0f;
	initBuffer();
}

void Cube::render(GLuint shaderProgramID)
{
	glBindVertexArray(vao);

	model = glm::mat4(1.f);
	model = glm::translate(model, pos);
	model = glm::scale(model, scale);

	drawCube(shaderProgramID);
}

void Cube::reset()
{
	initPos();
	color = vec3(1.0f, 0.0f, 0.0f);
}

bool Cube::moveCube()
{
	float  dt = TimeManager::GetInstance()->GetDeltaTime();
	pos.z += 0.7f * dt; // deltaTime // 1초동안 실행하는 횟수가 달라도, 그 1초동안의 모든 총 합산은 같아지게./
	return false;
}

bool Cube::moveFinal()
{
	if (pos.z >= 1.7f)
		return true;
	return false;
}

void Cube::changeEmpty()
{
	pos.x += 10.0f;
}

void Cube::changeRed()
{
	color.r = 1.0f;
	color.g = 0.0f;
	color.b = 0.0f;
}

void Cube::changeGreen()
{
	color.r = 0.0f;
	color.g = 1.0f;
	color.b = 0.0f;
}

void Cube::changeBlue()
{
	color.r = 0.0f;
	color.g = 0.0f;
	color.b = 1.0f;
}

void Cube::change_SmallSize()
{
	pos.y = 0.2f;
	scale.y = 0.4f;
}

void Cube::drawCube(GLuint shaderProgramID)
{
	cModel = glm::mat4(1.f);
	cModel = glm::translate(cModel, glm::vec3(0.f, 0.f, 0.f));
	cModel = glm::scale(cModel, vec3(1.0f, 1.0f, 1.0f));
	model = model * cModel;

	glUniform3f(glGetUniformLocation(shaderProgramID, "fColor"), color.r, color.g, color.b);
	glUniformMatrix4fv(glGetUniformLocation(shaderProgramID, "model"), 1, GL_FALSE, glm::value_ptr(model));
	glDrawElements(GL_TRIANGLES, CUBE_INDEX_COUNT, GL_UNSIGNED_BYTE, 0);
}

void Wall::init()
{
	for (int i = 0; i < 3; ++i)
	{
		for (int j = 0; j < 3; ++j)
		{
			cube[i][j].init();
			cube[i][j].reset();
			cube[i][j].setPosX(0.3f * j);
			cube[i][j].setPosY(0.3f * i);
		}
	}

	for (int i = 0; i < 36; ++i)
	{
		for (int j = 0; j < 3; ++j)
		{
			random_num[i][j] = dis(gen);
		}
	}
}

void Wall::WallReset()
{
	for (int i = 0; i < 3; ++i)
	{
		for (int j = 0; j < 3; ++j)
		{
			cube[i][j].reset();
			cube[i][j].setPosX(0.3f * j);
			cube[i][j].setPosY(0.3f * i);
		}
	}

	for (int i = 0; i < 36; ++i)
	{
		for (int j = 0; j < 3; ++j)
		{
			random_num[i][j] = dis(gen);
		}
	}
	cur_idx = 0;
}

void Wall::render(GLuint shaderProgramID)
{
	for (int i = 0; i < 3; ++i)
	{
		for (int j = 0; j < 3; ++j)
		{
			cube[i][j].render(shaderProgramID);
		}
	}
}

Cube Wall::getCube(int i, int j)
{
	return cube[i][j];
}

void Wall::moveWall()
{
	// 다음 웨이브 생성은 서버가 담당 -> Client::BlockCreateReceive 에서 벽을 리셋함
	for (int i = 0; i < 3; ++i)
	{
		for (int j = 0; j < 3; ++j)
		{
			cube[i][j].moveCube();
		}
	}
}

// 벽 모양만 만든다. 부딪힐 수 있는 칸 계산과 충돌 판정은 서버(GameRules::ComputeBlockedCells / IsHit)가 담당
void Wall::makeWall(int i, int j, int cur_idx)
{

	if (cur_idx >= 0 && cur_idx <= 9) // 1스테이지
	{
		if (random_num[i + cur_idx][j] % 2 == 0)
		{
			cube[i][j].changeEmpty(); // 랜덤으로 cube 를 비움
		}
		else if (0 == i) 
		{
			// 맨 아랫줄 세 칸이 모두 막히면 0번 칸을 비움
			if (2 == j and 0 != random_num[i + cur_idx][0] % 2 and 0 != random_num[i + cur_idx][1] % 2)
			{
				cube[0][0].changeEmpty();
			}
		}
	}


	else if (cur_idx >= 10 && cur_idx <= 19) // 2스테이지
	{
		if (random_num[i + cur_idx][j] % 3 == 0) // Red
		{
			cube[i][j].changeRed(); 
		}
		else if (random_num[i + cur_idx][j] % 3 == 1) // Green
		{
			cube[i][j].changeGreen();
		}
		else if (random_num[i + cur_idx][j] % 3 == 2) // Blue
		{
			cube[i][j].changeBlue();
		}
	}

	else if (cur_idx >= 20 && cur_idx <= 29) // 3스테이지
	{
		if (random_num[i + cur_idx][j] % 2 == 0) // Cube Size 작게 만듬
		{
			cube[i][j].change_SmallSize();
		}

		else if (0 == i) 
		{

			// 맨 아랫줄 세 칸이 모두 높으면 0번 칸을 낮춤
			if (2 == j and 0 != random_num[i + cur_idx][0] % 2 and 0 != random_num[i + cur_idx][1] % 2)
			{
				cube[0][0].change_SmallSize();
			}
		}
	}
}

