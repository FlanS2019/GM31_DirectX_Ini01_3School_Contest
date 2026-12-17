// propModel.cpp
#include "main.h"
#include "propModel.h"
#include "renderer.h"
#include "blockMesh.h"
#include <cstdio>
#include <cstring>

std::unordered_map<std::string, PropModel::Mesh*> PropModel::s_Meshes;
std::unordered_map<std::string, ID3D11ShaderResourceView*> PropModel::s_Textures;
std::unordered_map<std::string, PropModel::MaterialDef> PropModel::s_Materials;
bool PropModel::s_MaterialsLoaded = false;

namespace
{
	const char* kFolder = "model\\props\\";
}

void PropModel::LoadMaterials()
{
	s_MaterialsLoaded = true;
	std::string path = std::string(kFolder) + "props.mtl";
	FILE* file = fopen(path.c_str(), "rt");
	if (!file) return;

	char line[512];
	std::string current;
	while (fgets(line, sizeof(line), file))
	{
		char key[64] = {};
		if (sscanf(line, "%63s", key) != 1 || key[0] == '#') continue;
		if (strcmp(key, "newmtl") == 0)
		{
			char name[256] = {};
			sscanf(line, "%*s %255s", name);
			current = name;
			s_Materials[current] = { XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f), "", false };
		}
		else if (strcmp(key, "Kd") == 0 && !current.empty())
		{
			XMFLOAT4& d = s_Materials[current].diffuse;
			sscanf(line, "%*s %f %f %f", &d.x, &d.y, &d.z);
		}
		else if (strcmp(key, "map_Kd") == 0 && !current.empty())
		{
			char tex[256] = {};
			sscanf(line, "%*s %255s", tex);
			s_Materials[current].texture = tex;
		}
		else if (strcmp(key, "map_d") == 0 && !current.empty())
		{
			s_Materials[current].cutout = true; // テクスチャのアルファで切り抜く
		}
	}
	fclose(file);
}

ID3D11ShaderResourceView* PropModel::GetTexture(const std::string& file)
{
	if (file.empty()) return nullptr;
	auto it = s_Textures.find(file);
	if (it != s_Textures.end()) return it->second;

	std::string path = std::string(kFolder) + file;
	wchar_t wpath[MAX_PATH];
	MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, wpath, MAX_PATH);

	ID3D11ShaderResourceView* srv = nullptr;
	TexMetadata metadata{};
	ScratchImage image{};
	if (SUCCEEDED(LoadFromWICFile(wpath, WIC_FLAGS_NONE, &metadata, image)))
	{
		CreateShaderResourceView(Renderer::GetDevice(), image.GetImages(), image.GetImageCount(), metadata, &srv);
	}
	s_Textures[file] = srv; // 読めなかった時も nullptr を覚えておく(毎回読みに行かない)
	return srv;
}

PropModel::Mesh* PropModel::LoadMesh(const char* name)
{
	if (!s_MaterialsLoaded) LoadMaterials();

	std::string path = std::string(kFolder) + name + ".obj";
	FILE* file = fopen(path.c_str(), "rt");
	if (!file) return nullptr;

	// 変換済みのOBJ: v / vt / vn / usemtl / f(三角形のみ、a/b/c 形式)
	std::vector<XMFLOAT3> positions;
	std::vector<XMFLOAT2> texcoords;
	std::vector<XMFLOAT3> normals;
	std::vector<VERTEX_3D> vertices;
	Mesh* mesh = new Mesh();
	XMFLOAT3 lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);

	char line[512];
	while (fgets(line, sizeof(line), file))
	{
		if (line[0] == 'v' && line[1] == ' ')
		{
			XMFLOAT3 p;
			sscanf(line + 2, "%f %f %f", &p.x, &p.y, &p.z);
			positions.push_back(p);
			lo.x = (p.x < lo.x) ? p.x : lo.x; lo.y = (p.y < lo.y) ? p.y : lo.y; lo.z = (p.z < lo.z) ? p.z : lo.z;
			hi.x = (p.x > hi.x) ? p.x : hi.x; hi.y = (p.y > hi.y) ? p.y : hi.y; hi.z = (p.z > hi.z) ? p.z : hi.z;
		}
		else if (line[0] == 'v' && line[1] == 't')
		{
			XMFLOAT2 t;
			sscanf(line + 3, "%f %f", &t.x, &t.y);
			texcoords.push_back(t);
		}
		else if (line[0] == 'v' && line[1] == 'n')
		{
			XMFLOAT3 n;
			sscanf(line + 3, "%f %f %f", &n.x, &n.y, &n.z);
			normals.push_back(n);
		}
		else if (strncmp(line, "usemtl", 6) == 0)
		{
			char mat[256] = {};
			sscanf(line + 6, "%255s", mat);
			if (!mesh->subsets.empty()) mesh->subsets.back().count = (unsigned int)vertices.size() - mesh->subsets.back().start;
			Subset s;
			s.start = (unsigned int)vertices.size();
			s.count = 0;
			s.diffuse = XMFLOAT4(0.8f, 0.8f, 0.8f, 1.0f);
			s.texture = nullptr;
			s.cutout = false;
			auto it = s_Materials.find(mat);
			if (it != s_Materials.end())
			{
				s.diffuse = it->second.diffuse;
				s.texture = GetTexture(it->second.texture);
				s.cutout = it->second.cutout && s.texture;
			}
			mesh->subsets.push_back(s);
		}
		else if (line[0] == 'f' && line[1] == ' ')
		{
			int v[3], t[3], n[3];
			if (sscanf(line + 2, "%d/%d/%d %d/%d/%d %d/%d/%d", &v[0], &t[0], &n[0], &v[1], &t[1], &n[1], &v[2], &t[2], &n[2]) != 9) continue;
			if (mesh->subsets.empty())
			{
				Subset s = { (unsigned int)vertices.size(), 0, XMFLOAT4(0.8f, 0.8f, 0.8f, 1.0f), nullptr, false };
				mesh->subsets.push_back(s);
			}
			for (int k = 0; k < 3; k++)
			{
				VERTEX_3D vert{};
				if (v[k] >= 1 && v[k] <= (int)positions.size()) vert.Position = positions[v[k] - 1];
				if (t[k] >= 1 && t[k] <= (int)texcoords.size()) vert.TexCoord = texcoords[t[k] - 1];
				vert.Normal = (n[k] >= 1 && n[k] <= (int)normals.size()) ? normals[n[k] - 1] : XMFLOAT3(0.0f, 1.0f, 0.0f);
				vert.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
				vertices.push_back(vert);
			}
		}
	}
	fclose(file);
	if (!mesh->subsets.empty()) mesh->subsets.back().count = (unsigned int)vertices.size() - mesh->subsets.back().start;

	if (vertices.empty())
	{
		delete mesh;
		return nullptr;
	}

	D3D11_BUFFER_DESC bd{};
	bd.Usage = D3D11_USAGE_IMMUTABLE;
	bd.ByteWidth = (UINT)(sizeof(VERTEX_3D) * vertices.size());
	bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	D3D11_SUBRESOURCE_DATA sd{};
	sd.pSysMem = vertices.data();
	Renderer::GetDevice()->CreateBuffer(&bd, &sd, &mesh->vertexBuffer);
	mesh->vertexCount = (unsigned int)vertices.size();
	mesh->boundsMin = lo;
	mesh->boundsMax = hi;
	return mesh;
}

const PropModel::Mesh* PropModel::Get(const char* name)
{
	auto it = s_Meshes.find(name);
	if (it != s_Meshes.end()) return it->second;
	Mesh* mesh = LoadMesh(name);
	s_Meshes[name] = mesh; // 読めなかった名前も覚えておく
	return mesh;
}

void PropModel::DrawMesh(const Mesh* mesh, const XMMATRIX& world, const XMFLOAT4& tint, const XMFLOAT3& emission)
{
	if (!mesh || !mesh->vertexBuffer) return;

	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	context->IASetInputLayout(BlockMesh::GetVertexLayout());
	context->VSSetShader(BlockMesh::GetVertexShader(), NULL, 0);
	context->PSSetShader(BlockMesh::GetPixelShader(), NULL, 0);
	UINT stride = sizeof(VERTEX_3D);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, &mesh->vertexBuffer, &stride, &offset);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	Renderer::SetWorldMatrix(world);

	for (const Subset& s : mesh->subsets)
	{
		if (s.count == 0) continue;
		MATERIAL m{};
		m.Diffuse = XMFLOAT4(s.diffuse.x * tint.x, s.diffuse.y * tint.y, s.diffuse.z * tint.z, s.diffuse.w * tint.w);
		m.Ambient = m.Diffuse;
		m.Emission = XMFLOAT4(emission.x, emission.y, emission.z, 0.0f);
		m.TextureEnable = (s.texture != nullptr) ? TRUE : FALSE;
		m.Dummy[0] = s.cutout ? 0.5f : 0.0f; // シェーダー側の切り抜きのしきい値(0なら切り抜かない)
		Renderer::SetMaterial(m);
		if (s.texture) context->PSSetShaderResources(0, 1, &s.texture);
		context->Draw(s.count, s.start);
	}
}

void PropModel::DrawMeshBatch(const Mesh* mesh, const XMFLOAT4X4* const* worldsT, const XMFLOAT4* const* tints, int count)
{
	if (!mesh || !mesh->vertexBuffer || count <= 0) return;

	ID3D11DeviceContext* context = Renderer::GetDeviceContext();
	context->IASetInputLayout(BlockMesh::GetVertexLayout());
	context->VSSetShader(BlockMesh::GetVertexShader(), NULL, 0);
	context->PSSetShader(BlockMesh::GetPixelShader(), NULL, 0);
	UINT stride = sizeof(VERTEX_3D);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, &mesh->vertexBuffer, &stride, &offset);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	Renderer::SetUVTiling(1.0f, 1.0f);

	// 部品(幹・葉など)ごとに、並べた全部を描く(テクスチャの切り替えは部品ごとに1回)
	for (const Subset& s : mesh->subsets)
	{
		if (s.count == 0) continue;
		if (s.texture) context->PSSetShaderResources(0, 1, &s.texture);
		const XMFLOAT4* last = nullptr;
		for (int i = 0; i < count; i++)
		{
			const XMFLOAT4& tint = *tints[i];
			if (!last || last->x != tint.x || last->y != tint.y || last->z != tint.z || last->w != tint.w)
			{
				MATERIAL m{};
				m.Diffuse = XMFLOAT4(s.diffuse.x * tint.x, s.diffuse.y * tint.y, s.diffuse.z * tint.z, s.diffuse.w * tint.w);
				m.Ambient = m.Diffuse;
				m.Emission = XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
				m.TextureEnable = (s.texture != nullptr) ? TRUE : FALSE;
				m.Dummy[0] = s.cutout ? 0.5f : 0.0f;
				Renderer::SetMaterial(m);
				last = &tint;
			}
			Renderer::SetWorldMatrixTransposed(*worldsT[i]);
			context->Draw(s.count, s.start);
		}
	}
}

void PropModel::Draw(const char* name, const XMMATRIX& world, const XMFLOAT4& tint, const XMFLOAT3& emission)
{
	const Mesh* mesh = Get(name);
	if (!mesh || !mesh->vertexBuffer) return;
	DrawMesh(mesh, world, tint, emission);

	// BlockMesh で続けて描けるように、頂点バッファなどを戻しておく
	BlockMesh::Begin();
}

void PropModel::Draw(const char* name, const XMFLOAT3& position, float yaw, float scale, const XMFLOAT4& tint, const XMFLOAT3& emission)
{
	XMMATRIX world = XMMatrixScaling(scale, scale, scale) * XMMatrixRotationY(yaw) * XMMatrixTranslation(position.x, position.y, position.z);
	Draw(name, world, tint, emission);
}

XMMATRIX PropModel::FitMatrix(const Mesh* mesh, const XMFLOAT3& size)
{
	// モデルの外枠の中心を原点へ動かしてから、外枠が size になるように拡大する。
	// 厚みの無い板(地面など)は、その軸だけ拡大せず箱の上面に合わせる
	const float kFlat = 0.001f;
	float bx = mesh->boundsMax.x - mesh->boundsMin.x;
	float by = mesh->boundsMax.y - mesh->boundsMin.y;
	float bz = mesh->boundsMax.z - mesh->boundsMin.z;
	float cx = (mesh->boundsMin.x + mesh->boundsMax.x) * 0.5f;
	float cy = (mesh->boundsMin.y + mesh->boundsMax.y) * 0.5f;
	float cz = (mesh->boundsMin.z + mesh->boundsMax.z) * 0.5f;
	float sx = (bx > kFlat) ? size.x / bx : 1.0f;
	float sy = (by > kFlat) ? size.y / by : 1.0f;
	float sz = (bz > kFlat) ? size.z / bz : 1.0f;
	float lift = (by > kFlat) ? 0.0f : size.y * 0.5f;
	return XMMatrixTranslation(-cx, -cy, -cz) * XMMatrixScaling(sx, sy, sz) * XMMatrixTranslation(0.0f, lift, 0.0f);
}

void PropModel::DrawFit(const char* name, const XMFLOAT3& center, const XMFLOAT3& size, const XMMATRIX& rotation, const XMFLOAT4& tint, const XMFLOAT3& emission)
{
	const Mesh* mesh = Get(name);
	if (!mesh || !mesh->vertexBuffer) return;
	XMMATRIX world = FitMatrix(mesh, size) * rotation * XMMatrixTranslation(center.x, center.y, center.z);
	DrawMesh(mesh, world, tint, emission);
	BlockMesh::Begin();
}

void PropModel::DrawFit(const char* name, const XMFLOAT3& center, const XMFLOAT3& size, float yaw, const XMFLOAT4& tint, const XMFLOAT3& emission)
{
	DrawFit(name, center, size, XMMatrixRotationY(yaw), tint, emission);
}

void PropModel::DrawUnlit(const char* name, const XMMATRIX& world, const XMFLOAT4& tint)
{
	LIGHT saved = Renderer::GetLight();
	LIGHT unlit{};
	Renderer::SetLight(unlit);
	Draw(name, world, tint);
	Renderer::SetLight(saved);
}

void PropModel::ReleaseAll()
{
	for (auto& m : s_Meshes)
	{
		if (m.second)
		{
			if (m.second->vertexBuffer) m.second->vertexBuffer->Release();
			delete m.second;
		}
	}
	s_Meshes.clear();
	for (auto& t : s_Textures)
	{
		if (t.second) t.second->Release();
	}
	s_Textures.clear();
	s_Materials.clear();
	s_MaterialsLoaded = false;
}
