import random
import math

class Enemigo(MonoBehaviour):
    velocidad = 2.5
    vida: int = 3
    nombre = "Slime"

    def start(self):
        self.rb = self.GetComponent(Rigidbody2D)
        self.puntos = [x * x for x in range(5) if x > 1]
        self.datos = {"fuerza": 2, "magia": 5}
        print(f"Soy {self.nombre} con {self.vida} de vida y {len(self.datos)} datos")
        total = 0
        for i in range(1, 6):
            if i % 2 == 0:
                continue
            total += i
        print("suma impares:", total, 7 / 2, 7 // 2, -7 % 3, 2 ** 10)
        pares = {k: v * 2 for k, v in self.datos.items()}
        print(self.puntos, pares, "magia" in self.datos, "a,b".split(","), ", ".join(["x", "y"]))
        a, b = 1, 2
        a, b = b, a
        print(a, b, max(3, 9, 1), sorted([3, 1, 2], reverse=True), round(2.567, 2), abs(-4), str(10) + "!", int("42") + 1)
        texto = "  Hola Mundo  "
        print(texto.strip().upper(), texto.count("o"), texto[2:6], [1, 2, 3][-1], "%d puntos y %.1f seg" % (10, 2.5))
        try:
            x = [1, 2][5]
        except IndexError as e:
            print("Error capturado")
        if not []:
            print("vacía")
        self.StartCoroutine(self.patrullar())

    def patrullar(self):
        for i in range(2):
            yield WaitForSeconds(0.5)
            print("patrullo", i)

    def update(self):
        self.transform.position += Vector3.left * self.velocidad * Time.deltaTime

    def on_collision_enter_2d(self, choque):
        if choque.gameObject.CompareTag("Player"):
            self.vida -= 1
            print(f"golpe! vida={self.vida}")
