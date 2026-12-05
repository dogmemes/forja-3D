#include <iostream>
#include <vector>
#include <string>
using namespace std;

class Camara : public MonoBehaviour {
public:
    float suavidad = 5.0f;
    GameObject* objetivo;
    vector<int> numeros = {3, 1, 2};
    int frames = 0;

    void Start() override {
        objetivo = GameObject::Find("Jugador");
        cout << "Siguiendo a " << objetivo->name << " (" << numeros.size() << " números)" << endl;
        for (auto& n : numeros) cout << "n=" << n << endl;
        string s = "abc";
        s += "def";
        cout << s << " " << s.length() << " " << (5 > 3) << " " << 7 / 2 << endl;
    }

    void LateUpdate() override {
        frames++;
        Vector3 destino = objetivo->transform->position;
        transform->position = Vector3::Lerp(transform->position, destino, suavidad * Time::deltaTime);
        if (frames == 30) cout << "cámara en x>0: " << (transform->position.x > 0 ? "sí" : "no") << endl;
    }
};
