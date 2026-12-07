using UnityEngine;

// Forja: gira sin parar (grados por segundo en cada eje).
public class ForjaGirar : MonoBehaviour
{
    public float x = 0f;
    public float y = 90f;
    public float z = 0f;

    void Update()
    {
        transform.Rotate(x * Time.deltaTime, y * Time.deltaTime, z * Time.deltaTime);
    }
}
