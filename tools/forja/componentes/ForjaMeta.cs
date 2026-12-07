using UnityEngine;
using UnityEngine.SceneManagement;

// Forja: la meta (la bandera). Cuando el jugador la toca, se pasa a la escena que escribas.
// Si lo dejas vacío, solo muestra "¡Ganaste!" en la consola.
public class ForjaMeta : MonoBehaviour
{
    public string siguienteEscena = "";

    void Llegar(GameObject otro)
    {
        if (otro.GetComponent<ForjaJugador>() == null && !otro.CompareTag("Player")) return;
        Debug.Log("¡Ganaste!");
        if (siguienteEscena != "") SceneManager.LoadScene(siguienteEscena);
    }

    void OnTriggerEnter(Collider c) { Llegar(c.gameObject); }
    void OnTriggerEnter2D(Collider2D c) { Llegar(c.gameObject); }
    void OnCollisionEnter(Collision c) { Llegar(c.gameObject); }
    void OnCollisionEnter2D(Collision2D c) { Llegar(c.gameObject); }
}
