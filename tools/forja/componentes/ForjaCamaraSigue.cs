using UnityEngine;

// Forja: ponlo en la cámara y sigue al jugador desde atrás y arriba, suave.
public class ForjaCamaraSigue : MonoBehaviour
{
    public float distanciaX = 0f;
    public float distanciaY = 4f;
    public float distanciaZ = -8f;
    public float suavidad = 5f;
    public bool mirarAlJugador = true;

    void LateUpdate()
    {
        var j = ForjaGlobals.Get("jugador");
        if (j == null) j = GameObject.FindWithTag("Player");
        if (j == null) return;
        Vector3 destino = j.transform.position + new Vector3(distanciaX, distanciaY, distanciaZ);
        transform.position = Vector3.Lerp(transform.position, destino, Mathf.Clamp01(suavidad * Time.deltaTime));
        if (mirarAlJugador) transform.LookAt(j.transform.position);
    }
}
