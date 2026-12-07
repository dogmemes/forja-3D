using UnityEngine;

// Forja: algo para recoger. Gira y, cuando el jugador la toca, suma puntos y desaparece.
public class ForjaMoneda : MonoBehaviour
{
    public int puntos = 1;
    public float giro = 120f;

    void Update()
    {
        transform.Rotate(0, giro * Time.deltaTime, 0);
    }

    void Recoger(GameObject otro)
    {
        if (otro.GetComponent<ForjaJugador>() == null && !otro.CompareTag("Player")) return;
        ForjaGlobals.Add("puntos", puntos);
        Debug.Log("¡Puntos: " + ForjaGlobals.Num("puntos") + "!");
        Destroy(gameObject);
    }

    void OnTriggerEnter(Collider c) { Recoger(c.gameObject); }
    void OnTriggerEnter2D(Collider2D c) { Recoger(c.gameObject); }
    void OnCollisionEnter(Collision c) { Recoger(c.gameObject); }
    void OnCollisionEnter2D(Collision2D c) { Recoger(c.gameObject); }
}
